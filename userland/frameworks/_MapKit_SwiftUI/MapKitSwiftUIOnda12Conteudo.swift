// mOS — _MapKit_SwiftUI (o MapKit do SwiftUI): o protocolo MapContent, o construtor MapContentBuilder e os tipos dele
// (EmptyMapContent, TupleMapContent, _ConditionalMapContent, AnyMapContent), as conformidades do ForEach, Group,
// Optional, ModifiedContent e Never, o protocolo _MapContentModifier e os modificadores de conteúdo (tag, tint,
// stroke, foregroundStyle, mapOverlayLevel, annotationTitles...).
//
// Como o mapa é montado no mOS: o Map percorre o conteúdo por valor, com _mosColetarMapContent. Cada conteúdo primitivo
// (Marker, Annotation, MapPolyline...) acrescenta um registro (_MKElemento) ao coletor; os modificadores mudam o estado
// (_MKEstado) que desce para o conteúdo de dentro. O caminho pelo grafo de atributos (_makeMapContent) não tem entradas
// no mOS: o _GraphValue do SwiftUI do mOS não expõe o valor fora do módulo, então ele não produz saídas e o Map não
// depende dele (como no Charts do mOS).
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - entradas e saídas do protocolo

public struct _MapContentInputs {
    internal init() {}
}

public struct _MapContentOutputs {
    internal init() {}
}

/// O que desce pela coleta do conteúdo (só no mOS): o coletor e o estado dos modificadores de fora.
public struct _MOSMapContentColeta {
    internal let coletor: _MKColetor
    internal var estado: _MKEstado

    internal init(coletor: _MKColetor, estado: _MKEstado = _MKEstado()) {
        self.coletor = coletor
        self.estado = estado
    }
}

// MARK: - modelo interno do conteúdo

/// O estado que os modificadores de MapContent deixam para o conteúdo de dentro.
internal struct _MKEstado {
    var estilo: AnyShapeStyle? = nil
    var tracoEstilo: AnyShapeStyle? = nil
    var traco: StrokeStyle? = nil
    var tinta: AnyShapeStyle? = nil
    var tag: AnyHashable? = nil
    var titulos: Visibility = .automatic
    var subtitulos: Visibility = .automatic
    var nivel: MKOverlayLevel = .aboveRoads
    var acessorio: MapItemDetailSelectionAccessoryStyle? = nil
    var temAcessorio = false
}

internal enum _MKTipo { case marcador, alfinete, anotacao, usuario, linha, poligono, circulo }

/// O símbolo dentro do balão de um Marker.
internal enum _MKGlifo {
    case padrao
    case sistema(String)
    case imagem(String)
    case monograma(Text)
}

/// Um conteúdo primitivo coletado.
internal struct _MKElemento {
    var tipo: _MKTipo
    var coordenada = CLLocationCoordinate2D(latitude: 0, longitude: 0)
    var pontos: [MKMapPoint] = []
    var raio: CLLocationDistance = 0
    var geodesica = false
    var titulo: Text? = nil
    var subtitulo: Text? = nil
    var rotulo: AnyView? = nil
    var conteudo: AnyView? = nil
    var conteudoUsuario: ((UserLocation) -> AnyView)? = nil
    var glifo: _MKGlifo = .padrao
    var corFixa: Color? = nil
    var ancora: UnitPoint = .center
    var ancoraAcessorio: UnitPoint = .center
    var item: MKMapItem? = nil
    var selecionadoSempre = false
    var estado = _MKEstado()
    var ordem = 0

    init(_ tipo: _MKTipo) { self.tipo = tipo }

    /// a etiqueta de seleção: a do .tag(_:) ou, sem ela, o MKMapItem do Marker(item:)/Annotation(item:)
    var etiqueta: AnyHashable? {
        if let t = estado.tag { return t }
        if let i = item { return AnyHashable(i) }
        return nil
    }

    var ehSobreposicao: Bool { tipo == .linha || tipo == .poligono || tipo == .circulo }
}

/// Onde o conteúdo de um mapa é juntado.
internal final class _MKColetor {
    var elementos: [_MKElemento] = []

    func acrescentar(_ e: _MKElemento, _ coleta: _MOSMapContentColeta) {
        var r = e
        r.estado = coleta.estado
        r.ordem = elementos.count
        elementos.append(r)
    }

    /// junta o conteúdo num coletor novo, com estado limpo
    @MainActor
    static func coletar<C: MapContent>(_ c: C) -> [_MKElemento] {
        let k = _MKColetor()
        C._mosColetarMapContent(content: c, coleta: _MOSMapContentColeta(coletor: k))
        return k.elementos
    }
}

// MARK: - MapContent

/// O conteúdo de um Map: marcadores, anotações, sobreposições e as composições deles.
@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public protocol MapContent {
    associatedtype Body: MapContent
    @MapContentBuilder @MainActor @preconcurrency var body: Self.Body { get }
    @MainActor @preconcurrency static func _makeMapContent(content: _GraphValue<Self>, inputs: _MapContentInputs) -> _MapContentOutputs
    @MainActor @preconcurrency static func _mapContentCount(inputs: _MapContentInputs) -> Int?
    /// só no mOS: a coleta por valor que o Map usa para desenhar
    @MainActor static func _mosColetarMapContent(content: Self, coleta: _MOSMapContentColeta)
}

@available(macOS 14.0, iOS 17.0, *)
extension MapContent {
    /// sem entradas no mOS (ver o cabeçalho): o mapa é montado por _mosColetarMapContent
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<Self>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    /// conteúdo composto: a quantidade é a do body
    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? {
        Body._mapContentCount(inputs: inputs)
    }

    /// conteúdo composto: desce para o body
    @MainActor public static func _mosColetarMapContent(content: Self, coleta: _MOSMapContentColeta) {
        Body._mosColetarMapContent(content: content.body, coleta: coleta)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension MapContent where Body == Never {
    /// conteúdo primitivo: não tem body
    public var body: Never { fatalError("\(Self.self) é conteúdo de mapa primitivo") }
}

/// Abre um MapContent existencial e coleta (usado pelo TupleMapContent e pelo AnyMapContent).
@MainActor
internal func _mkColetarExistencial(_ c: any MapContent, _ coleta: _MOSMapContentColeta) {
    func abrir<C: MapContent>(_ v: C) { C._mosColetarMapContent(content: v, coleta: coleta) }
    abrir(c)
}

// MARK: - Never

@available(macOS 14.0, iOS 17.0, *)
extension Never {
    public typealias MapContentValue = Never
}

@available(macOS 14.0, iOS 17.0, *)
extension Never: MapContent {
    /// Never não tem valor: a quantidade não se conhece
    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { nil }

    @MainActor public static func _mosColetarMapContent(content: Never, coleta: _MOSMapContentColeta) {}
}

// MARK: - EmptyMapContent

@available(macOS 14.0, iOS 17.0, *)
@preconcurrency @MainActor public struct EmptyMapContent: MapContent {
    @MainActor @preconcurrency public init() {}

    /// vazio: nada a montar
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<EmptyMapContent>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: EmptyMapContent, coleta: _MOSMapContentColeta) {}

    public typealias Body = Never
}

// MARK: - construtor

@available(macOS 14.0, iOS 17.0, *)
@resultBuilder public struct MapContentBuilder {
    @_alwaysEmitIntoClient public static func buildExpression<Content>(_ content: Content) -> Content where Content: MapContent {
        content
    }

    @_alwaysEmitIntoClient public static func buildBlock() -> EmptyMapContent {
        EmptyMapContent()
    }

    @_alwaysEmitIntoClient public static func buildBlock<C>(_ content: C) -> C where C: MapContent {
        content
    }

    @_alwaysEmitIntoClient public static func buildIf<Content>(_ content: Content?) -> Content? where Content: MapContent {
        content
    }

    @_alwaysEmitIntoClient public static func buildEither<TrueContent, FalseContent>(first: TrueContent) -> _ConditionalMapContent<TrueContent, FalseContent> where TrueContent: MapContent, FalseContent: MapContent {
        _ConditionalMapContent(trueContent: first, falseType: FalseContent.self)
    }

    @_alwaysEmitIntoClient public static func buildEither<TrueContent, FalseContent>(second: FalseContent) -> _ConditionalMapContent<TrueContent, FalseContent> where TrueContent: MapContent, FalseContent: MapContent {
        _ConditionalMapContent(falseContent: second, trueType: TrueContent.self)
    }

    @_alwaysEmitIntoClient public static func buildLimitedAvailability(_ content: any MapContent) -> some MapContent {
        AnyMapContent(content)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient public static func buildBlock<each Content>(_ content: repeat each Content) -> TupleMapContent<(repeat each Content)> where repeat each Content: MapContent {
        TupleMapContent((repeat each content))
    }
}

// MARK: - TupleMapContent

@available(macOS 14.0, iOS 17.0, *)
@frozen public struct TupleMapContent<T>: MapContent {
    public var value: T

    @inlinable internal init(_ value: T) { self.value = value }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<TupleMapContent<T>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    /// a quantidade de cada elemento só se conhece pelo valor da tupla
    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { nil }

    /// cada elemento da tupla, na ordem (o construtor só põe MapContent nela)
    @MainActor public static func _mosColetarMapContent(content: TupleMapContent<T>, coleta: _MOSMapContentColeta) {
        for filho in Mirror(reflecting: content.value).children {
            if let c = filho.value as? any MapContent { _mkColetarExistencial(c, coleta) }
        }
    }

    public typealias Body = Never
}

// MARK: - _ConditionalMapContent

@available(macOS 14.0, iOS 17.0, *)
@frozen public struct _ConditionalMapContent<TrueContent, FalseContent> {
    @usableFromInline
    @frozen internal enum Storage {
        case trueContent(TrueContent)
        case falseContent(FalseContent)
    }

    @usableFromInline
    internal let storage: _ConditionalMapContent<TrueContent, FalseContent>.Storage

    @usableFromInline
    internal init(trueContent: TrueContent, falseType: FalseContent.Type) {
        storage = .trueContent(trueContent)
    }

    @usableFromInline
    internal init(falseContent: FalseContent, trueType: TrueContent.Type) {
        storage = .falseContent(falseContent)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension _ConditionalMapContent: MapContent where TrueContent: MapContent, FalseContent: MapContent {
    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<_ConditionalMapContent<TrueContent, FalseContent>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    /// os dois ramos com a mesma quantidade: essa; senão depende do ramo
    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? {
        let a = TrueContent._mapContentCount(inputs: inputs)
        let b = FalseContent._mapContentCount(inputs: inputs)
        return a == b ? a : nil
    }

    @MainActor public static func _mosColetarMapContent(content: _ConditionalMapContent<TrueContent, FalseContent>, coleta: _MOSMapContentColeta) {
        switch content.storage {
        case let .trueContent(t): TrueContent._mosColetarMapContent(content: t, coleta: coleta)
        case let .falseContent(f): FalseContent._mosColetarMapContent(content: f, coleta: coleta)
        }
    }

    public typealias Body = Never
}

// MARK: - AnyMapContent

@available(macOS 14.5, iOS 17.5, *)
public struct AnyMapContent: MapContent {
    internal let _coletar: @MainActor (_MOSMapContentColeta) -> Void
    internal let _quantidade: @MainActor (_MapContentInputs) -> Int?

    public init<Content>(_ base: Content) where Content: MapContent {
        _coletar = { Content._mosColetarMapContent(content: base, coleta: $0) }
        _quantidade = { Content._mapContentCount(inputs: $0) }
    }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<AnyMapContent>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    /// o tipo apagado não se conhece sem o valor
    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? { nil }

    @MainActor public static func _mosColetarMapContent(content: AnyMapContent, coleta: _MOSMapContentColeta) {
        content._coletar(coleta)
    }

    public typealias Body = Never
}

// MARK: - Optional

@available(macOS 14.0, iOS 17.0, *)
extension Optional: MapContent where Wrapped: MapContent {
    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<Optional<Wrapped>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor public static func _mosColetarMapContent(content: Optional<Wrapped>, coleta: _MOSMapContentColeta) {
        if let c = content { Wrapped._mosColetarMapContent(content: c, coleta: coleta) }
    }

    public typealias Body = Never
}

// MARK: - ForEach

@available(macOS 14.0, iOS 17.0, *)
extension ForEach: MapContent where Content: MapContent {
    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<ForEach<Data, ID, Content>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    /// uma passada por elemento dos dados
    @MainActor public static func _mosColetarMapContent(content: ForEach<Data, ID, Content>, coleta: _MOSMapContentColeta) {
        for e in content.data {
            Content._mosColetarMapContent(content: content.content(e), coleta: coleta)
        }
    }

    public typealias Body = Never
}

@available(macOS 14.0, iOS 17.0, *)
extension ForEach: DynamicMapContent where Content: MapContent {}

// Os inits públicos do ForEach no SwiftUI do mOS pedem Content: View, e o init interno que guarda o gerador de id é do
// pacote. O ForEach é montado com Text (uma View que não é MapContent, para não cair neste mesmo init) e reinterpretado:
// o leiaute dele (data, content, gerador de id, reuseID e contentID) não depende do tipo Content, e o content é trocado
// logo em seguida (o mesmo caminho do Charts do mOS).
@available(macOS 14.0, iOS 17.0, *)
extension ForEach where Content: MapContent {
    @MainActor public init(_ data: Data, @MapContentBuilder content: @escaping (Data.Element) -> Content) where ID == Data.Element.ID, Data.Element: Identifiable {
        let base = ForEach<Data, ID, Text>(data) { _ in Text(verbatim: "") }
        self = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        self.content = content
    }

    @MainActor public init(_ data: Data, id: KeyPath<Data.Element, ID>, @MapContentBuilder content: @escaping (Data.Element) -> Content) {
        let base = ForEach<Data, ID, Text>(data, id: id) { _ in Text(verbatim: "") }
        self = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        self.content = content
    }

    @_semantics("swiftui.requires_constant_range") @MainActor public init(_ data: Range<Int>, @MapContentBuilder content: @escaping (Int) -> Content) where Data == Range<Int>, ID == Int {
        let base = ForEach<Range<Int>, Int, Text>(data) { _ in Text(verbatim: "") }
        self = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        self.content = content
    }
}

// MARK: - DynamicMapContent

@available(macOS 14.0, iOS 17.0, *)
public protocol DynamicMapContent: MapContent {
    associatedtype Data: Collection
    var data: Self.Data { get }
}

// MARK: - Group

@available(macOS 14.0, iOS 17.0, *)
extension Group: MapContent where Content: MapContent {
    public init(@MapContentBuilder content: () -> Content) {
        self = Group._make(content: content())
    }

    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<Group<Content>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? {
        Content._mapContentCount(inputs: inputs)
    }

    /// o Group do SwiftUI do mOS é @frozen com um só campo (content, do pacote): o valor é o próprio conteúdo
    @MainActor public static func _mosColetarMapContent(content: Group<Content>, coleta: _MOSMapContentColeta) {
        Content._mosColetarMapContent(content: unsafeBitCast(content, to: Content.self), coleta: coleta)
    }
}

// MARK: - _MapContentModifier e ModifiedContent

@available(macOS 14.0, iOS 17.0, *)
public protocol _MapContentModifier {
    associatedtype Body: _MapContentModifier
    var body: Self.Body { get }
    static func _makeMapContent(modifier: _GraphValue<Self>, inputs: _MapContentInputs, body: @escaping (_MapContentInputs) -> _MapContentOutputs) -> _MapContentOutputs
    static func _mapContentCount(inputs: _MapContentInputs, body: @escaping (_MapContentInputs) -> Int?) -> Int?
    /// só no mOS: a coleta por valor (o modificador ajusta o estado e chama body com ele)
    @MainActor static func _mosColetarMapContent(modifier: Self, coleta: _MOSMapContentColeta, body: (_MOSMapContentColeta) -> Void)
}

@available(macOS 14.0, iOS 17.0, *)
extension _MapContentModifier {
    /// o modificador não muda a montagem: repassa ao conteúdo
    public static func _makeMapContent(modifier: _GraphValue<Self>, inputs: _MapContentInputs, body: @escaping (_MapContentInputs) -> _MapContentOutputs) -> _MapContentOutputs {
        body(inputs)
    }

    /// o modificador não muda a quantidade de conteúdo
    public static func _mapContentCount(inputs: _MapContentInputs, body: @escaping (_MapContentInputs) -> Int?) -> Int? {
        body(inputs)
    }

    @MainActor public static func _mosColetarMapContent(modifier: Self, coleta: _MOSMapContentColeta, body: (_MOSMapContentColeta) -> Void) {
        body(coleta)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension Never: _MapContentModifier {}

@available(macOS 14.0, iOS 17.0, *)
extension ModifiedContent: MapContent where Content: MapContent, Modifier: _MapContentModifier {
    /// sem entradas no mOS
    @MainActor @preconcurrency public static func _makeMapContent(content: _GraphValue<ModifiedContent<Content, Modifier>>, inputs: _MapContentInputs) -> _MapContentOutputs {
        _MapContentOutputs()
    }

    @MainActor @preconcurrency public static func _mapContentCount(inputs: _MapContentInputs) -> Int? {
        Modifier._mapContentCount(inputs: inputs) { Content._mapContentCount(inputs: $0) }
    }

    @MainActor public static func _mosColetarMapContent(content: ModifiedContent<Content, Modifier>, coleta: _MOSMapContentColeta) {
        Modifier._mosColetarMapContent(modifier: content.modifier, coleta: coleta) {
            Content._mosColetarMapContent(content: content.content, coleta: $0)
        }
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension ModifiedContent: DynamicMapContent where Content: DynamicMapContent, Modifier: _MapContentModifier {
    public var data: Content.Data { content.data }

    public typealias Data = Content.Data
}

@available(macOS 14.0, iOS 17.0, *)
extension MapContent {
    @usableFromInline
    internal func modifier<M>(_ modifier: M) -> ModifiedContent<Self, M> where M: _MapContentModifier {
        ModifiedContent(content: self, modifier: modifier)
    }
}

/// O modificador dos métodos de MapContent: muda o estado que desce para o conteúdo.
@available(macOS 14.0, iOS 17.0, *)
internal struct _MKModificador: _MapContentModifier {
    let aplicar: (inout _MKEstado) -> Void

    var body: Never { fatalError("_MKModificador é primitivo") }

    @MainActor static func _mosColetarMapContent(modifier: _MKModificador, coleta: _MOSMapContentColeta, body: (_MOSMapContentColeta) -> Void) {
        var c = coleta
        modifier.aplicar(&c.estado)
        body(c)
    }

    typealias Body = Never
}

// MARK: - modificadores de MapContent

@available(macOS 14.0, iOS 17.0, *)
extension MapContent {
    /// Mostra ou esconde os títulos dos marcadores e anotações.
    @MainActor @preconcurrency public func annotationTitles(_ visibility: Visibility) -> some MapContent {
        modifier(_MKModificador { $0.titulos = visibility })
    }

    /// Mostra ou esconde os subtítulos dos marcadores e anotações.
    @MainActor @preconcurrency public func annotationSubtitles(_ visibility: Visibility) -> some MapContent {
        modifier(_MKModificador { $0.subtitulos = visibility })
    }

    /// O acessório de detalhes que aparece quando um marcador com MKMapItem é selecionado (nil: nenhum).
    @available(macOS 15.0, iOS 18.0, *)
    @MainActor @preconcurrency public func mapItemDetailSelectionAccessory(_ style: MapItemDetailSelectionAccessoryStyle? = .automatic) -> some MapContent {
        modifier(_MKModificador { $0.acessorio = style; $0.temAcessorio = true })
    }

    /// A cor de destaque dos marcadores e anotações.
    @MainActor @preconcurrency public func tint<S>(_ tint: S) -> some MapContent where S: ShapeStyle {
        let t = AnyShapeStyle(tint)
        return modifier(_MKModificador { $0.tinta = t })
    }

    /// A etiqueta de seleção do conteúdo (o valor que o Map põe no vínculo selection).
    @MainActor @preconcurrency public func tag<V>(_ tag: V) -> some MapContent where V: Hashable {
        let h = AnyHashable(tag)
        return modifier(_MKModificador { $0.tag = h })
    }

    /// O traço das sobreposições (MapPolyline, MapPolygon, MapCircle), com estilo e largura.
    @MainActor @preconcurrency public func stroke(_ content: some ShapeStyle, lineWidth: CGFloat = 1) -> some MapContent {
        let s = AnyShapeStyle(content)
        return modifier(_MKModificador { $0.tracoEstilo = s; $0.traco = StrokeStyle(lineWidth: lineWidth) })
    }

    @MainActor @preconcurrency public func stroke(lineWidth: CGFloat = 1) -> some MapContent {
        modifier(_MKModificador { $0.traco = StrokeStyle(lineWidth: lineWidth) })
    }

    @MainActor @preconcurrency public func stroke(_ content: some ShapeStyle, style: StrokeStyle) -> some MapContent {
        let s = AnyShapeStyle(content)
        return modifier(_MKModificador { $0.tracoEstilo = s; $0.traco = style })
    }

    @MainActor @preconcurrency public func strokeStyle(style: StrokeStyle) -> some MapContent {
        modifier(_MKModificador { $0.traco = style })
    }

    /// O preenchimento das sobreposições (e a cor das linhas sem traço próprio).
    @MainActor @preconcurrency public func foregroundStyle(_ content: some ShapeStyle) -> some MapContent {
        let s = AnyShapeStyle(content)
        return modifier(_MKModificador { $0.estilo = s })
    }

    /// Em que nível do mapa a sobreposição fica (acima das ruas ou acima dos rótulos).
    @MainActor @preconcurrency public func mapOverlayLevel(level: MKOverlayLevel) -> some MapContent {
        modifier(_MKModificador { $0.nivel = level })
    }
}
