// ABI da fatia 5 (SwiftUI): tipos e membros públicos do swiftinterface do SDK que faltavam no SwiftUI do mOS.
// Os nomes e as assinaturas seguem o swiftinterface; os corpos são do mOS.
public import Foundation

// MARK: - MagnifyGesture

/// A pinça (macOS 14). O mOS ainda não entrega eventos de pinça do trackpad: o gesto existe, entra no grafo de gestos
/// e não dispara (o mesmo comportamento do MagnificationGesture do mOS).
public struct MagnifyGesture: Gesture, PubliclyPrimitiveGesture {
    public struct Value: Equatable, Sendable {
        public var time: Date
        public var magnification: CGFloat
        public var velocity: CGFloat
        public var startAnchor: UnitPoint
        public var startLocation: CGPoint

        public static func == (a: MagnifyGesture.Value, b: MagnifyGesture.Value) -> Bool {
            a.time == b.time && a.magnification == b.magnification && a.velocity == b.velocity
                && a.startAnchor == b.startAnchor && a.startLocation == b.startLocation
        }
    }

    public var minimumScaleDelta: CGFloat

    nonisolated public init(minimumScaleDelta: CGFloat = 0.01) {
        self.minimumScaleDelta = minimumScaleDelta
    }

    public static func _makeGesture(gesture: _GraphValue<MagnifyGesture>, inputs: _GestureInputs) -> _GestureOutputs<MagnifyGesture.Value> {
        makeGesture(gesture: gesture, inputs: inputs)
    }

    package var internalBody: some Gesture<MagnifyGesture.Value> {
        DragGesture(minimumDistance: .greatestFiniteMagnitude).map { v in
            MagnifyGesture.Value(time: v.time, magnification: 1, velocity: 0, startAnchor: .center,
                                 startLocation: v.startLocation)
        }
    }

    public typealias Body = Never
}

// MARK: - ReorderDifference

/// O que mudou numa reordenação: os itens movidos e para onde foram.
public struct ReorderDifference<ItemID, CollectionID> {
    public struct Destination {
        @frozen public enum Position {
            case before(ItemID)
            case end
        }

        public var collectionID: CollectionID
        public var position: ReorderDifference<ItemID, CollectionID>.Destination.Position

        public init(position: ReorderDifference<ItemID, CollectionID>.Destination.Position, collectionID: CollectionID) {
            self.position = position
            self.collectionID = collectionID
        }
    }

    public var sources: [ItemID]
    public var destination: ReorderDifference<ItemID, CollectionID>.Destination
}

extension ReorderDifference.Destination.Position: Equatable where ItemID: Equatable {
    public static func == (a: ReorderDifference<ItemID, CollectionID>.Destination.Position,
                           b: ReorderDifference<ItemID, CollectionID>.Destination.Position) -> Bool {
        switch (a, b) {
        case let (.before(x), .before(y)): return x == y
        case (.end, .end): return true
        default: return false
        }
    }
}

extension ReorderDifference.Destination.Position: Hashable where ItemID: Hashable {
    public func hash(into hasher: inout Hasher) {
        switch self {
        case let .before(id): hasher.combine(0); hasher.combine(id)
        case .end: hasher.combine(1)
        }
    }
}

extension ReorderDifference.Destination.Position: Sendable where ItemID: Sendable {}

extension ReorderDifference.Destination: Equatable where ItemID: Equatable, CollectionID: Equatable {
    public static func == (a: ReorderDifference<ItemID, CollectionID>.Destination,
                           b: ReorderDifference<ItemID, CollectionID>.Destination) -> Bool {
        a.position == b.position && a.collectionID == b.collectionID
    }
}

extension ReorderDifference.Destination: Hashable where ItemID: Hashable, CollectionID: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(position)
        hasher.combine(collectionID)
    }
}

extension ReorderDifference.Destination: Sendable where ItemID: Sendable, CollectionID: Sendable {}

extension ReorderDifference: Equatable where ItemID: Equatable, CollectionID: Equatable {
    public static func == (a: ReorderDifference<ItemID, CollectionID>, b: ReorderDifference<ItemID, CollectionID>) -> Bool {
        a.sources == b.sources && a.destination == b.destination
    }
}

extension ReorderDifference: Hashable where ItemID: Hashable, CollectionID: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(sources)
        hasher.combine(destination)
    }
}

extension ReorderDifference: Sendable where ItemID: Sendable, CollectionID: Sendable {}

// MARK: - BackgroundTask

/// Um tipo de tarefa em segundo plano que a cena pode atender. O mOS não tem agendador de tarefas em segundo plano:
/// os valores existem e se comparam, e a cena nunca recebe o pedido.
public struct BackgroundTask<Request, Response>: Sendable {
    let tipo: String
    let identificador: String?
    init(tipo: String, identificador: String? = nil) {
        self.tipo = tipo
        self.identificador = identificador
    }
}

extension BackgroundTask {
    public static var urlSession: BackgroundTask<String, Void> { .init(tipo: "urlSession") }

    public static func urlSession(_ identifier: String) -> BackgroundTask<Void, Void> {
        .init(tipo: "urlSession", identificador: identifier)
    }

    public static func urlSession(matching: @escaping @Sendable (String) -> Bool) -> BackgroundTask<String, Void> {
        .init(tipo: "urlSession")
    }

    public static var appRefresh: BackgroundTask<String?, Void> { .init(tipo: "appRefresh") }

    public static func processingTask(_ identifier: String) -> BackgroundTask<Void, Void> {
        .init(tipo: "processingTask", identificador: identifier)
    }

    public static func appRefresh(_ identifier: String) -> BackgroundTask<Void, Void> {
        .init(tipo: "appRefresh", identificador: identifier)
    }
}

// MARK: - ScrollTransitionConfiguration

/// Como uma transição de rolagem anda: interativa (segue a posição, por uma curva) ou animada (dispara ao cruzar o
/// limiar), e o limiar em que a vista conta como visível.
public struct ScrollTransitionConfiguration {
    var animacao: Animation?
    var curva: UnitCurve?
    var limiar: Threshold = .visible
    var identidade = false

    public static func animated(_ animation: Animation = .default) -> ScrollTransitionConfiguration {
        ScrollTransitionConfiguration(animacao: animation)
    }

    public static let animated: ScrollTransitionConfiguration = .animated()

    public static func interactive(timingCurve: UnitCurve = .easeInOut) -> ScrollTransitionConfiguration {
        ScrollTransitionConfiguration(curva: timingCurve)
    }

    public static let interactive: ScrollTransitionConfiguration = .interactive()

    public static let identity = ScrollTransitionConfiguration(identidade: true)

    public func animation(_ animation: Animation) -> ScrollTransitionConfiguration {
        var c = self
        c.animacao = animation
        return c
    }

    public func threshold(_ threshold: ScrollTransitionConfiguration.Threshold) -> ScrollTransitionConfiguration {
        var c = self
        c.limiar = threshold
        return c
    }
}

extension ScrollTransitionConfiguration {
    /// A fração da vista que precisa estar visível (0 a 1), mais um recuo em pontos a partir das bordas.
    public struct Threshold {
        var fracao: Double
        var recuo: Double

        public static let visible = Threshold(fracao: 0, recuo: 0)
        public static let hidden = Threshold(fracao: 1, recuo: 0)
        public static var centered: Threshold { Threshold(fracao: 0.5, recuo: 0) }

        public static func visible(_ amount: Double) -> Threshold {
            Threshold(fracao: min(max(amount, 0), 1), recuo: 0)
        }

        public func interpolated(towards other: Threshold, amount: Double) -> Threshold {
            Threshold(fracao: fracao + (other.fracao - fracao) * amount, recuo: recuo + (other.recuo - recuo) * amount)
        }

        public func inset(by distance: Double) -> Threshold {
            Threshold(fracao: fracao, recuo: recuo + distance)
        }
    }
}

// MARK: - WindowPlacement

/// Onde e com que tamanho uma janela abre. Os valores ausentes ficam com o padrão do sistema.
public struct WindowPlacement: Equatable {
    /// A posição relativa a outra janela (visionOS); no macOS só existe o valor.
    public struct Position: Equatable {
        let tipo: UInt8
        public static var utilityPanel: WindowPlacement.Position { Position(tipo: 1) }
        public static func == (a: WindowPlacement.Position, b: WindowPlacement.Position) -> Bool { a.tipo == b.tipo }
    }

    var ponto: CGPoint?
    var ancora: UnitPoint?
    var posicao: Position?
    var largura: CGFloat?
    var altura: CGFloat?
    var profundidade: CGFloat?

    public init(_ position: CGPoint? = nil, size: CGSize? = nil) {
        ponto = position
        largura = size?.width
        altura = size?.height
    }

    public init(x: CGFloat? = nil, y: CGFloat? = nil, width: CGFloat? = nil, height: CGFloat? = nil) {
        if x != nil || y != nil { ponto = CGPoint(x: x ?? 0, y: y ?? 0) }
        largura = width
        altura = height
    }

    public init(_ position: UnitPoint, size: CGSize? = nil) {
        ancora = position
        largura = size?.width
        altura = size?.height
    }

    public init(_ position: UnitPoint, width: CGFloat? = nil, height: CGFloat? = nil) {
        ancora = position
        largura = width
        altura = height
    }

    public init(_ position: WindowPlacement.Position? = nil) {
        posicao = position
    }

    public init(_ position: WindowPlacement.Position? = nil, size: CGSize? = nil) {
        posicao = position
        largura = size?.width
        altura = size?.height
    }

    public init(_ position: WindowPlacement.Position? = nil, width: CGFloat? = nil, height: CGFloat? = nil, depth: CGFloat? = nil) {
        posicao = position
        largura = width
        altura = height
        profundidade = depth
    }

    public static func == (a: WindowPlacement, b: WindowPlacement) -> Bool {
        a.ponto == b.ponto && a.ancora == b.ancora && a.posicao == b.posicao
            && a.largura == b.largura && a.altura == b.altura && a.profundidade == b.profundidade
    }
}

// MARK: - valores de toolbar, rolagem e documentos

/// Onde fica uma toolbar de conteúdo.
public struct ContentToolbarPlacement: Hashable, Sendable {
    let tipo: UInt8
    public static let tabViewSidebar = ContentToolbarPlacement(tipo: 0)
    public static func == (a: ContentToolbarPlacement, b: ContentToolbarPlacement) -> Bool { a.tipo == b.tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(tipo) }
}

/// Se a área segura se ajusta quando a toolbar se recolhe.
public struct ToolbarMinimizationSafeAreaAdjustment: Hashable, Sendable {
    let tipo: UInt8
    public static let automatic = ToolbarMinimizationSafeAreaAdjustment(tipo: 0)
    public static let enabled = ToolbarMinimizationSafeAreaAdjustment(tipo: 1)
    public static let disabled = ToolbarMinimizationSafeAreaAdjustment(tipo: 2)
    public static func == (a: ToolbarMinimizationSafeAreaAdjustment, b: ToolbarMinimizationSafeAreaAdjustment) -> Bool {
        a.tipo == b.tipo
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(tipo) }
}

/// O papel da toolbar (muda a disposição dos itens no iOS; no macOS todos desenham como a toolbar padrão).
public struct ToolbarRole: Sendable {
    let tipo: UInt8
    public static var automatic: ToolbarRole { ToolbarRole(tipo: 0) }
    public static var navigationStack: ToolbarRole { ToolbarRole(tipo: 1) }
    public static var browser: ToolbarRole { ToolbarRole(tipo: 2) }
    public static var editor: ToolbarRole { ToolbarRole(tipo: 3) }
}

/// Se uma forma de entrada (roda, gesto, teclas) rola a vista.
public struct ScrollInputBehavior: Sendable, Equatable {
    let tipo: UInt8
    public static let automatic = ScrollInputBehavior(tipo: 0)
    public static let enabled = ScrollInputBehavior(tipo: 1)
    public static let disabled = ScrollInputBehavior(tipo: 2)
    public static func == (a: ScrollInputBehavior, b: ScrollInputBehavior) -> Bool { a.tipo == b.tipo }
}

/// A origem de um documento novo (um modelo, uma cópia...), identificada por uma cadeia.
public struct DocumentCreationSource: Sendable, Hashable {
    let id: String
    public init(id: String) { self.id = id }
    public static func == (a: DocumentCreationSource, b: DocumentCreationSource) -> Bool { a.id == b.id }
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }
}

// MARK: - SelectionShapeStyle

/// A cor de seleção do sistema: no mOS, a cor de destaque.
public struct SelectionShapeStyle: ShapeStyle {
    public init() {}

    public func _apply(to shape: inout _ShapeStyle_Shape) {
        Color.accentColor._apply(to: &shape)
    }

    public static func _apply(to type: inout _ShapeStyle_ShapeType) {
        Color._apply(to: &type)
    }

    public typealias Resolved = Never
}

// MARK: - ToolbarContentBuilder com conteúdo personalizável

extension ToolbarContentBuilder {
    public static func buildBlock<Content>(_ content: Content) -> some CustomizableToolbarContent
        where Content: CustomizableToolbarContent {
        content
    }

    public static func buildIf<Content>(_ content: Content?) -> Content? where Content: CustomizableToolbarContent {
        content
    }

    public static func buildEither<TrueContent, FalseContent>(first: TrueContent) -> _ConditionalContent<TrueContent, FalseContent>
        where TrueContent: CustomizableToolbarContent, FalseContent: CustomizableToolbarContent {
        _ConditionalContent(_storage: .trueContent(first))
    }

    public static func buildEither<TrueContent, FalseContent>(second: FalseContent) -> _ConditionalContent<TrueContent, FalseContent>
        where TrueContent: CustomizableToolbarContent, FalseContent: CustomizableToolbarContent {
        _ConditionalContent(_storage: .falseContent(second))
    }
}

// MARK: - Section

extension Section {
    @usableFromInline
    internal static func create(isExpanded: Binding<Bool>? = nil, content: Content, header: Parent, footer: Footer) -> Section<Parent, Content, Footer> {
        var s = Section(header: header, content: content, footer: footer)
        s.isExpanded = isExpanded
        return s
    }
}

extension Section where Footer == EmptyView {
    @_silgen_name("$s7SwiftUI7SectionVA2A9EmptyViewVRs0_rlE10isExpanded7content6headerACyxq_AEGAA7BindingVySbG_q_yXExyXEtcfC")
    @usableFromInline
    internal init(__isExpanded: Binding<Bool>, @ViewBuilder content: () -> Content, @ViewBuilder header: () -> Parent) {
        self.init(header: header(), content: content(), footer: EmptyView())
        self.isExpanded = __isExpanded
    }
}

// MARK: - List com dados e seleção

extension List {
    @_disfavoredOverload
    nonisolated public init<Data, RowContent>(_ data: Data, selection: Binding<SelectionValue>,
                                              @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, Data.Element.ID, RowContent>, Data: RandomAccessCollection, RowContent: View,
        Data.Element: Identifiable {
        self.init(selection: selection) { ForEach(data, content: rowContent) }
    }

    @_disfavoredOverload
    nonisolated public init<Data, ID, RowContent>(_ data: Data, id: KeyPath<Data.Element, ID>, selection: Binding<SelectionValue>,
                                                  @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, ID, RowContent>, Data: RandomAccessCollection, ID: Hashable, RowContent: View {
        self.init(selection: selection) { ForEach(data, id: id, content: rowContent) }
    }

    nonisolated public init<RowContent>(_ data: Range<Int>, selection: Binding<Set<SelectionValue>>?,
                                        @ViewBuilder rowContent: @escaping (Int) -> RowContent)
        where Content == ForEach<Range<Int>, Int, HStack<RowContent>>, RowContent: View {
        self.init(selection: selection) { ForEach(data) { i in HStack { rowContent(i) } } }
    }

    @_disfavoredOverload
    nonisolated public init<RowContent>(_ data: Range<Int>, selection: Binding<SelectionValue>,
                                        @ViewBuilder rowContent: @escaping (Int) -> RowContent)
        where Content == ForEach<Range<Int>, Int, HStack<RowContent>>, RowContent: View {
        self.init(selection: selection) { ForEach(data) { i in HStack { rowContent(i) } } }
    }

    // as formas antigas (macOS 10.15 a 11), com a linha dentro de um HStack
    @usableFromInline @_disfavoredOverload
    nonisolated internal init<Data, RowContent>(_ data: Data, selection: Binding<Set<SelectionValue>>?,
                                                @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, Data.Element.ID, HStack<RowContent>>, Data: RandomAccessCollection, RowContent: View,
        Data.Element: Identifiable {
        self.init(selection: selection) { ForEach(data) { e in HStack { rowContent(e) } } }
    }

    @usableFromInline @_disfavoredOverload
    nonisolated internal init<Data, ID, RowContent>(_ data: Data, id: KeyPath<Data.Element, ID>, selection: Binding<Set<SelectionValue>>?,
                                                    @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, ID, HStack<RowContent>>, Data: RandomAccessCollection, ID: Hashable, RowContent: View {
        self.init(selection: selection) { ForEach(data, id: id) { e in HStack { rowContent(e) } } }
    }

    @usableFromInline @_disfavoredOverload
    nonisolated internal init<Data, RowContent>(_ data: Data, selection: Binding<SelectionValue?>?,
                                                @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, Data.Element.ID, HStack<RowContent>>, Data: RandomAccessCollection, RowContent: View,
        Data.Element: Identifiable {
        self.init(selection: selection) { ForEach(data) { e in HStack { rowContent(e) } } }
    }

    @usableFromInline @_disfavoredOverload
    nonisolated internal init<Data, ID, RowContent>(_ data: Data, id: KeyPath<Data.Element, ID>, selection: Binding<SelectionValue?>?,
                                                    @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, ID, HStack<RowContent>>, Data: RandomAccessCollection, ID: Hashable, RowContent: View {
        self.init(selection: selection) { ForEach(data, id: id) { e in HStack { rowContent(e) } } }
    }

    @usableFromInline @_disfavoredOverload
    nonisolated internal init<RowContent>(_ data: Range<Int>, selection: Binding<SelectionValue?>?,
                                          @ViewBuilder rowContent: @escaping (Int) -> RowContent)
        where Content == ForEach<Range<Int>, Int, HStack<RowContent>>, RowContent: View {
        self.init(selection: selection) { ForEach(data) { i in HStack { rowContent(i) } } }
    }
}

extension List where SelectionValue == Never {
    @usableFromInline @_disfavoredOverload
    nonisolated internal init<Data, RowContent>(_ data: Data, @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, Data.Element.ID, HStack<RowContent>>, Data: RandomAccessCollection, RowContent: View,
        Data.Element: Identifiable {
        self.init { ForEach(data) { e in HStack { rowContent(e) } } }
    }

    @usableFromInline @_disfavoredOverload
    nonisolated internal init<Data, ID, RowContent>(_ data: Data, id: KeyPath<Data.Element, ID>,
                                                    @ViewBuilder rowContent: @escaping (Data.Element) -> RowContent)
        where Content == ForEach<Data, ID, HStack<RowContent>>, Data: RandomAccessCollection, ID: Hashable, RowContent: View {
        self.init { ForEach(data, id: id) { e in HStack { rowContent(e) } } }
    }

    @usableFromInline @_disfavoredOverload
    nonisolated internal init<RowContent>(_ data: Range<Int>, @ViewBuilder rowContent: @escaping (Int) -> RowContent)
        where Content == ForEach<Range<Int>, Int, HStack<RowContent>>, RowContent: View {
        self.init { ForEach(data) { i in HStack { rowContent(i) } } }
    }
}

// MARK: - Text.AlignmentStrategy / Text.WritingDirectionStrategy
// Na Apple moram numa extensão do Text dentro do SwiftUI (o nome mangled leva o contexto de extensão), por isso
// ficam no módulo de UI e não no core.

extension Text {
    /// Como o alinhamento de várias linhas é interpretado: pela direção do layout, pela direção da escrita do
    /// conteúdo, ou o padrão do sistema (o da direção do layout).
    public struct AlignmentStrategy: Hashable, Sendable {
        private let tipo: UInt8
        private init(_ tipo: UInt8) { self.tipo = tipo }
        public static let layoutBased = AlignmentStrategy(0)
        public static let writingDirectionBased = AlignmentStrategy(1)
        public static let `default` = AlignmentStrategy(0)
        public static func == (a: AlignmentStrategy, b: AlignmentStrategy) -> Bool { a.tipo == b.tipo }
        public func hash(into hasher: inout Hasher) { hasher.combine(tipo) }
    }

    /// De onde vem a direção da escrita: do layout, do conteúdo do texto, ou o padrão (o do layout).
    public struct WritingDirectionStrategy: Hashable, Sendable {
        private let tipo: UInt8
        private init(_ tipo: UInt8) { self.tipo = tipo }
        public static let layoutBased = WritingDirectionStrategy(0)
        public static let contentBased = WritingDirectionStrategy(1)
        public static let `default` = WritingDirectionStrategy(0)
        public static func == (a: WritingDirectionStrategy, b: WritingDirectionStrategy) -> Bool { a.tipo == b.tipo }
        public func hash(into hasher: inout Hasher) { hasher.combine(tipo) }
    }
}
