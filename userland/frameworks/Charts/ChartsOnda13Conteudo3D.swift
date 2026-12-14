// mOS — Charts.framework, onda 13: o conteúdo dos gráficos 3D (macOS 26+). O protocolo Chart3DContent e o
// construtor dele, o protocolo dos modificadores, as marcas em 3D (PointMark, RuleMark e RectangleMark com z, e o
// SurfacePlot), os modificadores (foregroundStyle, symbol, symbolSize, symbolRotation, metalness, roughness), as
// formas dos símbolos e os estilos de superfície. Assinaturas do Charts.swiftinterface do MacOSX.sdk; código do mOS.
// O Chart3D (a view, a câmera e o desenho) está em ChartsOnda13Chart3D.swift.
//
// Como no Chart 2D (ver o cabeçalho de ChartsOnda7Conteudo.swift), o Chart3D percorre o conteúdo por valor: cada
// marca acrescenta um registro (_C3DMarca) ao coletor, e os modificadores mudam o estado (_C3DEstado) que desce para
// as marcas de dentro. _makeChart3DContent (o caminho pelo grafo de atributos) não tem entradas no mOS: o
// _GraphValue do SwiftUI do mOS não expõe o valor fora do módulo.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - modelo interno

internal enum _C3DTipo { case ponto, regra, retangulo, superficie }

/// A forma de um símbolo 3D.
internal enum _C3DForma: Hashable { case esfera, cilindro, cone, cubo }

/// O que um estilo de superfície pede: cor pela altura (com gradiente e faixa de y opcionais) ou pela normal.
internal enum _C3DSuperficie: Hashable {
    case altura(Gradient?, ClosedRange<CGFloat>?)
    case normal
}

/// O estado que os modificadores de Chart3DContent deixam para as marcas de dentro.
internal struct _C3DEstado {
    /// a cor, quando o estilo é uma Color (é ela que recebe a luz); o estilo genérico é pintado sem sombreado
    var cor: Color? = nil
    var estilo: AnyShapeStyle? = nil
    var estiloPor: _CV? = nil
    var superficie: _C3DSuperficie? = nil
    var forma: _C3DForma? = nil
    var tamanho: CGFloat? = nil
    /// quatérnio (x, y, z, w)
    var rotacao: (Double, Double, Double, Double)? = nil
    var metalico: Double = 0
    var aspereza: Double = 0.5
}

/// Um registro de marca 3D coletado.
internal struct _C3DMarca {
    var tipo: _C3DTipo
    var x: _CCanal? = nil
    var y: _CCanal? = nil
    var z: _CCanal? = nil
    var funcao: (@Sendable (Double, Double) -> Double)? = nil
    var rotulos: (x: Text, y: Text, z: Text)? = nil
    var estado = _C3DEstado()
    var ordem = 0

    init(_ tipo: _C3DTipo) { self.tipo = tipo }
}

/// Onde as marcas de um Chart3D são juntadas.
internal final class _C3DColetor {
    var marcas: [_C3DMarca] = []

    func acrescentar(_ m: _C3DMarca, _ estado: _C3DEstado) {
        var r = m
        r.estado = estado
        r.ordem = marcas.count
        marcas.append(r)
    }
}

// MARK: - entradas e saídas

public struct _Chart3DContentInputs {
    internal init() {}
}

public struct _Chart3DContentOutputs {
    internal init() {}
}

/// As entradas da coleta por valor do mOS (o coletor e o estado dos modificadores de fora).
public struct _Chart3DContentCollectInputs {
    internal var _coletor: _C3DColetor
    internal var _estado: _C3DEstado

    internal init(_coletor: _C3DColetor, _estado: _C3DEstado = _C3DEstado()) {
        self._coletor = _coletor
        self._estado = _estado
    }
}

// MARK: - Chart3DContent

/// O conteúdo de um gráfico 3D: marcas, superfícies e as composições delas.
@available(macOS 26.0, iOS 26.0, *)
@preconcurrency @MainActor public protocol Chart3DContent {
    associatedtype Body: Chart3DContent
    @Chart3DContentBuilder @MainActor @preconcurrency var body: Self.Body { get }
    @MainActor @preconcurrency static func _makeChart3DContent(content: _GraphValue<Self>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs
    /// a coleta por valor do mOS (tem implementação padrão: o conteúdo composto desce para o body)
    @MainActor @preconcurrency static func _collectChart3DContent(content: Self, inputs: _Chart3DContentCollectInputs)
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DContent {
    /// sem entradas no mOS (ver o cabeçalho): o gráfico é montado por _collectChart3DContent
    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<Self>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    /// a quantidade de marcas não se sabe sem o valor (o mOS não monta pelo grafo)
    @MainActor @preconcurrency public static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? { nil }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: Self, inputs: _Chart3DContentCollectInputs) {
        Body._collectChart3DContent(content: content.body, inputs: inputs)
    }
}

// MARK: - construtor

@available(macOS 26.0, iOS 26.0, *)
@resultBuilder public struct Chart3DContentBuilder {
    @_alwaysEmitIntoClient public static func buildExpression<Content>(_ expression: Content) -> Content where Content: Chart3DContent {
        expression
    }

    @_alwaysEmitIntoClient public static func buildBlock() -> some Chart3DContent {
        BuilderEmpty()
    }

    @_alwaysEmitIntoClient public static func buildBlock<Content>(_ components: Content) -> Content where Content: Chart3DContent {
        components
    }

    @_alwaysEmitIntoClient @_disfavoredOverload public static func buildBlock<each Content>(_ content: repeat each Content) -> some Chart3DContent where repeat each Content: Chart3DContent {
        BuilderTuple(elements: (repeat each content))
    }

    @_alwaysEmitIntoClient public static func buildLimitedAvailability<Content>(_ components: Content) -> some Chart3DContent where Content: Chart3DContent {
        components
    }

    @_alwaysEmitIntoClient public static func buildOptional<Content>(_ component: Content) -> Content where Content: Chart3DContent {
        component
    }

    @_alwaysEmitIntoClient public static func buildEither<C1, C2>(first component: C1) -> BuilderConditional<C1, C2> where C1: Chart3DContent, C2: Chart3DContent {
        BuilderConditional<C1, C2>(storage: .trueContent(component))
    }

    @_alwaysEmitIntoClient public static func buildEither<C1, C2>(second component: C2) -> BuilderConditional<C1, C2> where C1: Chart3DContent, C2: Chart3DContent {
        BuilderConditional<C1, C2>(storage: .falseContent(component))
    }
}

// MARK: - conformidades dos tipos dos construtores

@available(macOS 26.0, iOS 26.0, *)
extension BuilderConditional: Chart3DContent where TrueContent: Chart3DContent, FalseContent: Chart3DContent {
    @MainActor @preconcurrency public var body: Never { fatalError("BuilderConditional é primitivo") }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<BuilderConditional<TrueContent, FalseContent>>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    /// um ramo só: o tamanho não se sabe sem o valor
    public static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? { nil }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: BuilderConditional<TrueContent, FalseContent>, inputs: _Chart3DContentCollectInputs) {
        switch content.storage {
        case let .trueContent(t): TrueContent._collectChart3DContent(content: t, inputs: inputs)
        case let .falseContent(f): FalseContent._collectChart3DContent(content: f, inputs: inputs)
        }
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Optional: Chart3DContent where Wrapped: Chart3DContent {
    @MainActor @preconcurrency public var body: Never { fatalError("Optional é conteúdo primitivo") }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<Optional<Wrapped>>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: Optional<Wrapped>, inputs: _Chart3DContentCollectInputs) {
        if let c = content { Wrapped._collectChart3DContent(content: c, inputs: inputs) }
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension BuilderEmpty: Chart3DContent {
    @usableFromInline
    @MainActor @preconcurrency internal static func _makeChart3DContent(content: _GraphValue<BuilderEmpty>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @_implements(Chart3DContent, body)
    @usableFromInline
    @MainActor @preconcurrency internal var _body: Never { fatalError("BuilderEmpty é primitivo") }

    @usableFromInline
    @MainActor @preconcurrency internal static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? { 0 }

    /// vazio: não acrescenta marca
    @usableFromInline
    @MainActor @preconcurrency internal static func _collectChart3DContent(content: BuilderEmpty, inputs: _Chart3DContentCollectInputs) {}
}

@available(macOS 26.0, iOS 26.0, *)
extension BuilderTuple: Chart3DContent where repeat each T: Chart3DContent {
    @usableFromInline
    @MainActor @preconcurrency internal var body: Never { fatalError("BuilderTuple é primitivo") }

    @usableFromInline
    @MainActor @preconcurrency internal static func _makeChart3DContent(content: _GraphValue<BuilderTuple<repeat each T>>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @usableFromInline
    @MainActor @preconcurrency internal static func _collectChart3DContent(content: BuilderTuple<repeat each T>, inputs: _Chart3DContentCollectInputs) {
        func um<C: Chart3DContent>(_ c: C) {
            C._collectChart3DContent(content: c, inputs: inputs)
        }
        repeat um(each content.elements)
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Never: Chart3DContent {
    /// Never não tem valor: nada a montar
    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<Never>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @_implements(Chart3DContent, body)
    public var _body: Never { switch self {} }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: Never, inputs: _Chart3DContentCollectInputs) {
        switch content {}
    }
}

// MARK: - ForEach

@available(macOS 26.0, iOS 26.0, *)
extension ForEach: Chart3DContent where Content: Chart3DContent {
    @MainActor @preconcurrency public var body: Never { fatalError("ForEach é conteúdo primitivo") }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<ForEach<Data, ID, Content>>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    /// uma passada por elemento dos dados
    @MainActor @preconcurrency public static func _collectChart3DContent(content: ForEach<Data, ID, Content>, inputs: _Chart3DContentCollectInputs) {
        for e in content.data {
            Content._collectChart3DContent(content: content.content(e), inputs: inputs)
        }
    }
}

// Como no ForEach do Chart 2D (ChartsOnda7Conteudo.swift): o ForEach é montado com Text e reinterpretado; o leiaute
// dele não depende do tipo Content, e o content é trocado logo em seguida.
@available(macOS 26.0, iOS 26.0, *)
extension ForEach where Content: Chart3DContent {
    @_disfavoredOverload nonisolated public init(_ data: Data, @Chart3DContentBuilder content: @escaping (Data.Element) -> Content) where ID == Data.Element.ID, Data.Element: Identifiable {
        self = ForEach._c3d(data, content: content)
    }

    @_disfavoredOverload nonisolated public init(_ data: Data, id: KeyPath<Data.Element, ID>, @Chart3DContentBuilder content: @escaping (Data.Element) -> Content) {
        let base = ForEach<Data, ID, Text>(data, id: id) { _ in Text(verbatim: "") }
        self = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        self.content = content
    }

    nonisolated internal static func _c3d(_ data: Data, content: @escaping (Data.Element) -> Content) -> ForEach<Data, ID, Content> where ID == Data.Element.ID, Data.Element: Identifiable {
        let base = ForEach<Data, ID, Text>(data) { _ in Text(verbatim: "") }
        var r = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        r.content = content
        return r
    }

    nonisolated internal static func _c3d(_ data: Data, id: KeyPath<Data.Element, ID>, content: @escaping (Data.Element) -> Content) -> ForEach<Data, ID, Content> {
        let base = ForEach<Data, ID, Text>(data, id: id) { _ in Text(verbatim: "") }
        var r = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        r.content = content
        return r
    }
}

// MARK: - modificadores

/// Um modificador de conteúdo 3D.
@available(macOS 26.0, iOS 26.0, *)
public protocol _Chart3DContentModifier {
    associatedtype Body: _Chart3DContentModifier
    var body: Self.Body { get }
    static func _makeChart3DContent(modifier: _GraphValue<Self>, inputs: _Chart3DContentInputs, body: @escaping (_Chart3DContentInputs) -> _Chart3DContentOutputs) -> _Chart3DContentOutputs
    static func _chart3DContentCount(inputs: _Chart3DContentInputs, body: @escaping (_Chart3DContentInputs) -> Int?) -> Int?
    /// a coleta por valor do mOS (tem implementação padrão: desce para o body do modificador)
    static func _collectChart3DContent(modifier: Self, inputs: _Chart3DContentCollectInputs, body: (_Chart3DContentCollectInputs) -> Void)
}

@available(macOS 26.0, iOS 26.0, *)
extension _Chart3DContentModifier {
    /// sem grafo no mOS: só o conteúdo de dentro
    public static func _makeChart3DContent(modifier: _GraphValue<Self>, inputs: _Chart3DContentInputs, body: @escaping (_Chart3DContentInputs) -> _Chart3DContentOutputs) -> _Chart3DContentOutputs {
        body(inputs)
    }

    /// um modificador não muda a quantidade de marcas
    public static func _chart3DContentCount(inputs: _Chart3DContentInputs, body: @escaping (_Chart3DContentInputs) -> Int?) -> Int? {
        body(inputs)
    }

    public static func _collectChart3DContent(modifier: Self, inputs: _Chart3DContentCollectInputs, body: (_Chart3DContentCollectInputs) -> Void) {
        Body._collectChart3DContent(modifier: modifier.body, inputs: inputs, body: body)
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Never: _Chart3DContentModifier {}

@available(macOS 26.0, iOS 26.0, *)
extension ModifiedContent: Chart3DContent where Content: Chart3DContent, Modifier: _Chart3DContentModifier {
    @MainActor @preconcurrency public var body: Never { fatalError("ModifiedContent é primitivo") }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<ModifiedContent<Content, Modifier>>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    public static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? {
        Modifier._chart3DContentCount(inputs: inputs) { _ in nil }
    }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: ModifiedContent<Content, Modifier>, inputs: _Chart3DContentCollectInputs) {
        Modifier._collectChart3DContent(modifier: content.modifier, inputs: inputs) { i in
            MainActor.assumeIsolated { Content._collectChart3DContent(content: content.content, inputs: i) }
        }
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DContent {
    @usableFromInline
    nonisolated internal func modifier<M>(_ modifier: M) -> some Chart3DContent where M: _Chart3DContentModifier {
        ModifiedContent(content: self, modifier: modifier)
    }
}

/// O modificador primitivo do mOS: muda o estado que desce para as marcas.
internal struct _C3DModEstado: _Chart3DContentModifier {
    typealias Body = Never
    var mudar: (inout _C3DEstado) -> Void
    var body: Never { fatalError("_C3DModEstado é primitivo") }

    static func _collectChart3DContent(modifier: _C3DModEstado, inputs: _Chart3DContentCollectInputs, body: (_Chart3DContentCollectInputs) -> Void) {
        var i = inputs
        modifier.mudar(&i._estado)
        body(i)
    }
}

/// O estilo de primeiro plano de um conteúdo 3D: uma cor ou um ShapeStyle, um estilo de superfície, ou a cor por
/// um valor dos dados (as cores da paleta, na ordem em que os valores aparecem).
@usableFromInline
internal struct Chart3DForegroundStyle: _Chart3DContentModifier {
    @usableFromInline typealias Body = Never
    enum Tipo {
        case estilo(AnyShapeStyle, Color?)
        case superficie(_C3DSuperficie)
        case por(_CV)
    }
    var tipo: Tipo
    @usableFromInline var body: Never { fatalError("Chart3DForegroundStyle é primitivo") }

    @usableFromInline
    static func _collectChart3DContent(modifier: Chart3DForegroundStyle, inputs: _Chart3DContentCollectInputs, body: (_Chart3DContentCollectInputs) -> Void) {
        var i = inputs
        switch modifier.tipo {
        case let .estilo(e, c): i._estado.estilo = e; i._estado.cor = c; i._estado.estiloPor = nil
        case let .superficie(s): i._estado.superficie = s
        case let .por(v): i._estado.estiloPor = v; i._estado.cor = nil; i._estado.estilo = nil
        }
        body(i)
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DContent {
    @_disfavoredOverload nonisolated public func foregroundStyle(_ style: some ShapeStyle) -> some Chart3DContent {
        modifier(Chart3DForegroundStyle(tipo: .estilo(AnyShapeStyle(style), style as? Color)))
    }

    nonisolated public func foregroundStyle(_ surfaceStyle: some Chart3DSurfaceStyle) -> some Chart3DContent {
        modifier(Chart3DForegroundStyle(tipo: .superficie(surfaceStyle._resolve()._tipo)))
    }

    @_disfavoredOverload nonisolated public func foregroundStyle<D>(by value: PlottableValue<D>) -> some Chart3DContent where D: Plottable {
        modifier(Chart3DForegroundStyle(tipo: .por(value._inicio)))
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DContent {
    /// 0 (dielétrico) a 1 (metal): o brilho fica mais forte e o difuso mais escuro
    nonisolated public func metalness(_ ratio: Double) -> some Chart3DContent {
        let r = min(max(ratio, 0), 1)
        return modifier(_C3DModEstado { $0.metalico = r })
    }

    /// 0 (liso, brilho pequeno e forte) a 1 (áspero, sem brilho)
    nonisolated public func roughness(_ ratio: Double) -> some Chart3DContent {
        let r = min(max(ratio, 0), 1)
        return modifier(_C3DModEstado { $0.aspereza = r })
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DContent {
    nonisolated public func symbol<S>(_ symbol: S) -> some Chart3DContent where S: Chart3DSymbolShape {
        let f = (symbol as? BasicChart3DSymbolShape)?._forma ?? .esfera
        return modifier(_C3DModEstado { $0.forma = f })
    }

    nonisolated public func symbolRotation(_ rotation: Rotation3D) -> some Chart3DContent {
        let q = rotation.quaternion.vector
        let n = (q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w).squareRoot()
        let r = n > 0 ? (q.x / n, q.y / n, q.z / n, q.w / n) : (0.0, 0.0, 0.0, 1.0)
        return modifier(_C3DModEstado { $0.rotacao = r })
    }

    /// o diâmetro do símbolo, em pontos
    @_disfavoredOverload nonisolated public func symbolSize(_ size: CGFloat) -> some Chart3DContent {
        let s = max(size, 0)
        return modifier(_C3DModEstado { $0.tamanho = s })
    }
}

// MARK: - marcas em 3D

@available(macOS 26.0, iOS 26.0, *)
extension PointMark: Chart3DContent {
    @_implements(Chart3DContent, body)
    @MainActor @preconcurrency public var _body: Never { fatalError("PointMark é primitiva") }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<PointMark>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @MainActor @preconcurrency public static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? { 1 }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: PointMark, inputs: _Chart3DContentCollectInputs) {
        var m = _C3DMarca(.ponto)
        m.x = content._m.x; m.y = content._m.y; m.z = content._m.z
        inputs._coletor.acrescentar(m, inputs._estado)
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension RectangleMark: Chart3DContent {
    @_implements(Chart3DContent, body)
    @MainActor @preconcurrency public var _body: Never { fatalError("RectangleMark é primitiva") }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<RectangleMark>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @MainActor @preconcurrency public static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? { 1 }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: RectangleMark, inputs: _Chart3DContentCollectInputs) {
        var m = _C3DMarca(.retangulo)
        m.x = content._m.x; m.y = content._m.y; m.z = content._m.z
        inputs._coletor.acrescentar(m, inputs._estado)
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension RuleMark: Chart3DContent {
    @_implements(Chart3DContent, body)
    @MainActor @preconcurrency public var _body: Never { fatalError("RuleMark é primitiva") }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<RuleMark>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @MainActor @preconcurrency public static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? { 1 }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: RuleMark, inputs: _Chart3DContentCollectInputs) {
        var m = _C3DMarca(.regra)
        m.x = content._m.x; m.y = content._m.y; m.z = content._m.z
        inputs._coletor.acrescentar(m, inputs._estado)
    }
}

/// A superfície y = f(x, z), amostrada sobre os domínios x e z do gráfico.
@available(macOS 26.0, iOS 26.0, *)
@MainActor @preconcurrency public struct SurfacePlot: Chart3DContent {
    internal var _rotulos: (x: Text, y: Text, z: Text)
    internal var _funcao: @Sendable (Double, Double) -> Double

    @MainActor @preconcurrency public var body: Never { fatalError("SurfacePlot é primitivo") }

    nonisolated public init(x: Text, y: Text, z: Text, function: @escaping @Sendable (_ x: Double, _ z: Double) -> Double) {
        _rotulos = (x, y, z)
        _funcao = function
    }

    nonisolated public init(x: LocalizedStringKey, y: LocalizedStringKey, z: LocalizedStringKey, function: @escaping @Sendable (_ x: Double, _ z: Double) -> Double) {
        _rotulos = (Text(x), Text(y), Text(z))
        _funcao = function
    }

    @_disfavoredOverload nonisolated public init(x: LocalizedStringResource, y: LocalizedStringResource, z: LocalizedStringResource, function: @escaping @Sendable (_ x: Double, _ z: Double) -> Double) {
        _rotulos = (Text(String(localized: x)), Text(String(localized: y)), Text(String(localized: z)))
        _funcao = function
    }

    @_disfavoredOverload nonisolated public init(x: some StringProtocol, y: some StringProtocol, z: some StringProtocol, function: @escaping @Sendable (_ x: Double, _ z: Double) -> Double) {
        _rotulos = (Text(String(x)), Text(String(y)), Text(String(z)))
        _funcao = function
    }

    @MainActor @preconcurrency public static func _makeChart3DContent(content: _GraphValue<SurfacePlot>, inputs: _Chart3DContentInputs) -> _Chart3DContentOutputs {
        _Chart3DContentOutputs()
    }

    @MainActor @preconcurrency public static func _chart3DContentCount(inputs: _Chart3DContentInputs) -> Int? { 1 }

    @MainActor @preconcurrency public static func _collectChart3DContent(content: SurfacePlot, inputs: _Chart3DContentCollectInputs) {
        var m = _C3DMarca(.superficie)
        m.funcao = content._funcao
        m.rotulos = content._rotulos
        inputs._coletor.acrescentar(m, inputs._estado)
    }

    public typealias Body = Never
}

@available(macOS 26.0, iOS 26.0, *)
extension SurfacePlot: @unchecked Sendable {}

// MARK: - símbolos

/// A forma do símbolo de um PointMark em 3D.
@available(macOS 26.0, iOS 26.0, *)
public protocol Chart3DSymbolShape {}

@available(macOS 26.0, iOS 26.0, *)
public struct BasicChart3DSymbolShape: Chart3DSymbolShape {
    internal var _forma: _C3DForma

    internal init(_forma: _C3DForma) { self._forma = _forma }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DSymbolShape where Self == BasicChart3DSymbolShape {
    public static var sphere: BasicChart3DSymbolShape { BasicChart3DSymbolShape(_forma: .esfera) }
    public static var cylinder: BasicChart3DSymbolShape { BasicChart3DSymbolShape(_forma: .cilindro) }
    public static var cone: BasicChart3DSymbolShape { BasicChart3DSymbolShape(_forma: .cone) }
    public static var cube: BasicChart3DSymbolShape { BasicChart3DSymbolShape(_forma: .cubo) }
}

// MARK: - estilos de superfície

/// Um estilo de superfície já resolvido.
@available(macOS 26.0, iOS 26.0, *)
public struct _Chart3DResolvedSurfaceStyle {
    internal var _tipo: _C3DSuperficie

    internal init(_tipo: _C3DSuperficie) { self._tipo = _tipo }
}

/// Como uma superfície é colorida.
@available(macOS 26.0, iOS 26.0, *)
public protocol Chart3DSurfaceStyle: Hashable {
    func _resolve() -> _Chart3DResolvedSurfaceStyle
}

@available(macOS 26.0, iOS 26.0, *)
public struct BasicChart3DSurfaceStyle: @preconcurrency Chart3DSurfaceStyle {
    internal var _tipo: _C3DSuperficie

    internal init(_tipo: _C3DSuperficie) { self._tipo = _tipo }

    @MainActor public func _resolve() -> _Chart3DResolvedSurfaceStyle {
        _Chart3DResolvedSurfaceStyle(_tipo: _tipo)
    }

    public static func == (a: BasicChart3DSurfaceStyle, b: BasicChart3DSurfaceStyle) -> Bool {
        a._tipo == b._tipo
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_tipo)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension Chart3DSurfaceStyle where Self == BasicChart3DSurfaceStyle {
    /// a cor sobe com a altura (y), num gradiente frio → quente
    public static var heightBased: BasicChart3DSurfaceStyle { BasicChart3DSurfaceStyle(_tipo: .altura(nil, nil)) }

    public static func heightBased(_ gradient: Gradient, yRange: ClosedRange<CGFloat>? = nil) -> Self {
        BasicChart3DSurfaceStyle(_tipo: .altura(gradient, yRange))
    }

    public static func heightBased(yRange: ClosedRange<CGFloat>) -> Self {
        BasicChart3DSurfaceStyle(_tipo: .altura(nil, yRange))
    }

    /// a cor vem da direção da normal de cada ponto da superfície
    public static var normalBased: BasicChart3DSurfaceStyle { BasicChart3DSurfaceStyle(_tipo: .normal) }
}
