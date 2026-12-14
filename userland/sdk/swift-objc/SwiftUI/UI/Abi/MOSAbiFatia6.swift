// ABI da fatia 6 no módulo de UI: tipos e membros que os apps compilados com o SDK da Apple pedem ao SwiftUI e ao
// SwiftUICore. Os tipos novos de nível de topo (Chirality, Prominence) têm o mesmo nome mangled em qualquer dos dois
// módulos (os dois usam -module-abi-name SwiftUI), então moram aqui, junto de quem os usa.
// As assinaturas seguem o SwiftUI.swiftinterface do MacOSX.sdk; os corpos são do mOS.
public import Foundation
public import OpenSwiftUICore
public import CoreGraphics

// MARK: - Chirality

/// A mão (esquerda ou direita) de onde veio um evento espacial.
@available(macOS 26.0, *)
@frozen public enum Chirality: Hashable, Sendable {
    case left
    case right
}

// MARK: - Prominence

/// O destaque de um elemento (cabeçalho de seção, controle): padrão ou aumentado.
@available(macOS 12.0, *)
public enum Prominence: Hashable, Sendable {
    case standard
    case increased
}

// MARK: - SpatialEventCollection

/// Os eventos espaciais (toques, ponteiro) ativos num quadro, na ordem em que começaram.
@available(macOS 15.0, *)
public struct SpatialEventCollection: Collection {
    public struct Event: Identifiable, Hashable {
        public struct ID: Hashable {
            var _valor: Int
            init(_valor: Int) { self._valor = _valor }
            public static func == (a: ID, b: ID) -> Bool { a._valor == b._valor }
            public func hash(into hasher: inout Hasher) { hasher.combine(_valor) }
        }

        public enum Kind: Hashable {
            case touch
            case directPinch
            case indirectPinch
            case pencil
            case pointer
        }

        public enum Phase: Hashable {
            case active
            case ended
            case cancelled
        }

        /// Orientação do dispositivo de entrada (caneta): altitude e azimute.
        public struct InputDevicePose: Hashable {
            public var altitude: Angle
            public var azimuth: Angle
            init(altitude: Angle, azimuth: Angle) {
                self.altitude = altitude
                self.azimuth = azimuth
            }
            public static func == (a: InputDevicePose, b: InputDevicePose) -> Bool {
                a.altitude == b.altitude && a.azimuth == b.azimuth
            }
            public func hash(into hasher: inout Hasher) {
                hasher.combine(altitude.radians)
                hasher.combine(azimuth.radians)
            }
        }

        public var id: ID
        public var timestamp: TimeInterval
        public var kind: Kind
        public var location: CGPoint
        public var phase: Phase
        public var modifierKeys: EventModifiers
        var _pose: InputDevicePose?
        @available(macOS 26.0, *)
        public var inputDevicePose: InputDevicePose? {
            get { _pose }
            set { _pose = newValue }
        }
        var _mao: Int8 = -1
        @available(macOS 26.0, *)
        public var chirality: Chirality? {
            get { _mao == 0 ? .left : (_mao == 1 ? .right : nil) }
            set { _mao = newValue == nil ? -1 : (newValue == .left ? 0 : 1) }
        }

        init(id: ID, timestamp: TimeInterval, kind: Kind, location: CGPoint, phase: Phase,
             modifierKeys: EventModifiers = []) {
            self.id = id
            self.timestamp = timestamp
            self.kind = kind
            self.location = location
            self.phase = phase
            self.modifierKeys = modifierKeys
        }

        public static func == (a: Event, b: Event) -> Bool {
            a.id == b.id && a.timestamp == b.timestamp && a.kind == b.kind && a.location == b.location
                && a.phase == b.phase && a.modifierKeys == b.modifierKeys && a._pose == b._pose && a._mao == b._mao
        }
        public func hash(into hasher: inout Hasher) {
            hasher.combine(id)
            hasher.combine(timestamp)
            hasher.combine(kind)
            hasher.combine(location.x)
            hasher.combine(location.y)
            hasher.combine(phase)
            hasher.combine(modifierKeys.rawValue)
            hasher.combine(_pose)
            hasher.combine(_mao)
        }
    }

    var _eventos: [Event]

    init(_eventos: [Event]) { self._eventos = _eventos }

    /// O evento com o identificador dado, se ele está na coleção.
    public subscript(index: Event.ID) -> Event? {
        _eventos.first { $0.id == index }
    }

    public struct Iterator: IteratorProtocol {
        var _base: IndexingIterator<[Event]>
        public mutating func next() -> Event? { _base.next() }
    }

    public func makeIterator() -> Iterator { Iterator(_base: _eventos.makeIterator()) }

    public struct Index: Comparable {
        var _pos: Int
        public static func < (lhs: Index, rhs: Index) -> Bool { lhs._pos < rhs._pos }
        public static func == (a: Index, b: Index) -> Bool { a._pos == b._pos }
    }

    public var startIndex: Index { Index(_pos: 0) }
    public var endIndex: Index { Index(_pos: _eventos.count) }
    public subscript(position: Index) -> Event { _eventos[position._pos] }
    public func index(after i: Index) -> Index { Index(_pos: i._pos + 1) }
}

// MARK: - DragConfiguration

/// As operações que um arrasto permite dentro e fora do app.
@available(macOS 26.0, *)
public struct DragConfiguration {
    public struct OperationsWithinApp: Sendable {
        var _copia: Bool
        var _move: Bool
        var _apaga: Bool
        var _apelido: Bool = false
        public var allowAlias: Bool {
            get { _apelido }
            set { _apelido = newValue }
        }
        public init(allowCopy: Bool = true, allowMove: Bool = false, allowDelete: Bool = false) {
            _copia = allowCopy
            _move = allowMove
            _apaga = allowDelete
        }
        /// Dentro do app a cópia vale por padrão; mover só se pedido.
        public init(allowMove: Bool = false) {
            self.init(allowCopy: true, allowMove: allowMove, allowDelete: false)
        }
    }

    public struct OperationsOutsideApp: Sendable {
        var _copia: Bool
        var _move: Bool
        var _apaga: Bool
        var _apelido: Bool = false
        public var allowAlias: Bool {
            get { _apelido }
            set { _apelido = newValue }
        }
        public init(allowCopy: Bool = true, allowMove: Bool = false, allowDelete: Bool = false) {
            _copia = allowCopy
            _move = allowMove
            _apaga = allowDelete
        }
        public init(allowCopy: Bool = true) {
            self.init(allowCopy: allowCopy, allowMove: false, allowDelete: false)
        }
    }

    var _dentro: OperationsWithinApp
    var _fora: OperationsOutsideApp

    public var operationsWithinApp: OperationsWithinApp {
        get { _dentro }
        set { _dentro = newValue }
    }
    public var operationsOutsideApp: OperationsOutsideApp {
        get { _fora }
        set { _fora = newValue }
    }

    public init(operationsWithinApp: OperationsWithinApp = .init(), operationsOutsideApp: OperationsOutsideApp = .init()) {
        _dentro = operationsWithinApp
        _fora = operationsOutsideApp
    }
    /// Mover vale dentro e fora do app; a cópia continua permitida.
    public init(allowMove: Bool) {
        self.init(operationsWithinApp: .init(allowCopy: true, allowMove: allowMove, allowDelete: false),
                  operationsOutsideApp: .init(allowCopy: true, allowMove: allowMove, allowDelete: false))
    }
    public init(allowMove: Bool, allowDelete: Bool) {
        self.init(operationsWithinApp: .init(allowCopy: true, allowMove: allowMove, allowDelete: allowDelete),
                  operationsOutsideApp: .init(allowCopy: true, allowMove: allowMove, allowDelete: allowDelete))
    }
}

@available(macOS 26.0, *)
extension DragConfiguration: CustomDebugStringConvertible {
    public var debugDescription: String {
        func ops(_ c: Bool, _ m: Bool, _ d: Bool, _ a: Bool) -> String {
            var p: [String] = []
            if c { p.append("copy") }
            if m { p.append("move") }
            if d { p.append("delete") }
            if a { p.append("alias") }
            return "[" + p.joined(separator: ", ") + "]"
        }
        return "DragConfiguration(withinApp: " + ops(_dentro._copia, _dentro._move, _dentro._apaga, _dentro._apelido)
            + ", outsideApp: " + ops(_fora._copia, _fora._move, _fora._apaga, _fora._apelido) + ")"
    }
}

// MARK: - ToolbarPlacement

/// Onde fica uma barra que a toolbar controla (visibilidade, fundo, esquema de cor).
@available(macOS 13.0, *)
public struct ToolbarPlacement {
    enum _Papel: Hashable {
        case automatica, janela, inferior, navegacao, abas, ornamento, status, acessorio(AnyHashable)
    }
    let _papel: _Papel

    init(_papel: _Papel) { self._papel = _papel }

    public static var automatic: ToolbarPlacement { .init(_papel: .automatica) }
    public static var bottomBar: ToolbarPlacement { .init(_papel: .inferior) }
    public static var navigationBar: ToolbarPlacement { .init(_papel: .navegacao) }
    public static var windowToolbar: ToolbarPlacement { .init(_papel: .janela) }
    public static var tabBar: ToolbarPlacement { .init(_papel: .abas) }
    public static func accessoryBar<ID>(id: ID) -> ToolbarPlacement where ID: Hashable {
        .init(_papel: .acessorio(AnyHashable(id)))
    }
    @available(macOS 14.0, *)
    @usableFromInline
    internal static func backDeployable_accessoryBar<ID>(id: ID) -> ToolbarPlacement where ID: Hashable {
        accessoryBar(id: id)
    }
    public static var bottomOrnament: ToolbarPlacement { .init(_papel: .ornamento) }
    public static var statusBar: ToolbarPlacement { .init(_papel: .status) }
}

@available(macOS, introduced: 13.0, deprecated: 14.0, renamed: "accessoryBar")
extension ToolbarPlacement {
    public init<ID>(id: ID) where ID: Hashable {
        self.init(_papel: .acessorio(AnyHashable(id)))
    }
}

// MARK: - TextSelection

/// A seleção num campo de texto: um intervalo, vários, ou o ponto de inserção.
@available(macOS 15.0, *)
public struct TextSelection: Equatable, Hashable {
    public enum Indices: Equatable, Hashable {
        case selection(Range<String.Index>)
        case multiSelection(RangeSet<String.Index>)
    }

    public var indices: Indices

    public init(range: Range<String.Index>) { indices = .selection(range) }
    public init(ranges: RangeSet<String.Index>) { indices = .multiSelection(ranges) }
    public init(insertionPoint: String.Index) { indices = .selection(insertionPoint..<insertionPoint) }

    /// O lado a que o cursor se prende numa quebra de linha. O texto do mOS não distingue os lados: automático.
    public var affinity: TextSelectionAffinity { .automatic }

    /// Verdadeiro quando a seleção é só o cursor, sem texto marcado.
    public var isInsertion: Bool {
        switch indices {
        case .selection(let r): return r.isEmpty
        case .multiSelection(let rs): return rs.ranges.allSatisfy { $0.isEmpty }
        }
    }
}

// MARK: - ScrollTargetBehaviorContext

/// O que um comportamento de alvo de rolagem sabe ao ajustar o alvo: o alvo original, a velocidade, os tamanhos
/// do conteúdo e do contêiner, os eixos e o ambiente.
@available(macOS 14.0, *)
@dynamicMemberLookup
public struct ScrollTargetBehaviorContext {
    var _alvo: ScrollTarget
    var _velocidade: CGVector
    var _conteudo: CGSize
    var _conteiner: CGSize
    var _eixos: Axis.Set
    var _ambiente: EnvironmentValues

    init(originalTarget: ScrollTarget, velocity: CGVector, contentSize: CGSize, containerSize: CGSize,
         axes: Axis.Set, environment: EnvironmentValues) {
        _alvo = originalTarget
        _velocidade = velocity
        _conteudo = contentSize
        _conteiner = containerSize
        _eixos = axes
        _ambiente = environment
    }

    public var originalTarget: ScrollTarget { _alvo }
    public var velocity: CGVector { _velocidade }
    public var contentSize: CGSize { _conteudo }
    public var containerSize: CGSize { _conteiner }
    public var axes: Axis.Set { _eixos }
    public subscript<T>(dynamicMember keyPath: KeyPath<EnvironmentValues, T>) -> T { _ambiente[keyPath: keyPath] }
}

// MARK: - PlaceholderTextShapeStyle

/// O estilo do texto de marcador de posição (o cinza claro dos campos vazios).
@available(macOS 14.0, *)
@frozen public struct PlaceholderTextShapeStyle: ShapeStyle {
    public init() {}
    public func _apply(to shape: inout _ShapeStyle_Shape) {
        Color(.sRGB, white: 0, opacity: 0.25)._apply(to: &shape)
    }
}

// MARK: - SettingsLink

/// Um botão que abre a janela de Ajustes do app (pela ação openSettings do ambiente).
@available(macOS 14.0, *)
public struct SettingsLink<Label>: View where Label: View {
    let _rotulo: Label
    @Environment(\.openSettings) private var _abrirAjustes

    public init(@ViewBuilder label: () -> Label) { _rotulo = label() }

    public var body: some View {
        Button { _abrirAjustes() } label: { _rotulo }
    }
}

// MARK: - EditableCollectionContent

/// O conteúdo de um ForEach com ações de edição (apagar, mover) sobre uma coleção ligada.
@available(macOS 13.0, *)
public struct EditableCollectionContent<Content, Data> {
    var _linhas: [AnyView] = []
}

@available(macOS 13.0, *)
extension EditableCollectionContent: View where Content: View {
    @MainActor @preconcurrency public var body: some View {
        ForEach(0..<_linhas.count, id: \.self) { i in _linhas[i] }
    }
}

// MARK: - WidgetConfiguration

/// A configuração de um widget. O mOS não tem a central de widgets: o protocolo existe para que os tipos que o
/// app declara carreguem.
@available(macOS 11.0, *)
@preconcurrency @MainActor public protocol WidgetConfiguration {
    associatedtype Body: WidgetConfiguration
    @MainActor @preconcurrency var body: Self.Body { get }
}

@available(macOS 11.0, *)
extension Never: WidgetConfiguration {}

// MARK: - modificadores de View e de ToolbarContent

private struct _MOSHeaderProminenceKey: EnvironmentKey {
    static var defaultValue: Prominence { .standard }
}

extension EnvironmentValues {
    var _mosHeaderProminence: Prominence {
        get { self[_MOSHeaderProminenceKey.self] }
        set { self[_MOSHeaderProminenceKey.self] = newValue }
    }
}

extension View {
    /// O destaque dos cabeçalhos de seção dentro desta view.
    @available(macOS 12.0, *)
    nonisolated public func headerProminence(_ prominence: Prominence) -> some View {
        environment(\._mosHeaderProminence, prominence)
    }

    /// Afasta a view dos cantos arredondados do contêiner nas bordas dadas. As janelas do mOS não têm cantos que
    /// cubram o conteúdo, então a view fica onde está.
    @available(macOS 26.0, *)
    nonisolated public func containerCornerOffset(_ edges: Edge.Set, sizeToFit: Bool = false) -> some View {
        self
    }
}

extension View {
    /// Não desliga a inversão de cores nesta view: o mOS não tem o modo de cores invertidas.
    @available(macOS 11.0, *)
    nonisolated public func accessibilityIgnoresInvertColors(_ active: Bool = true) -> some View { self }

    /// Marca a view como protegida contra captura de tela. O compositor do mOS não exclui regiões da captura.
    @available(macOS 26.0, *)
    nonisolated public func contentCaptureProtected(_ isActive: Bool = true) -> some View { self }

    /// Liga ou desliga os efeitos de foco do ponteiro. A view do mOS não desenha efeito de ponteiro sozinha.
    @available(macOS 15.0, *)
    nonisolated public func hoverEffectDisabled(_ disabled: Bool = true) -> some View { self }

    /// Ajustes de fala do leitor de tela. O mOS não tem leitor de tela, então a view sai igual.
    @available(macOS 12.0, *)
    nonisolated public func speechAlwaysIncludesPunctuation(_ value: Bool = true) -> some View { self }
    @available(macOS 12.0, *)
    nonisolated public func speechSpellsOutCharacters(_ value: Bool = true) -> some View { self }
    @available(macOS 12.0, *)
    nonisolated public func speechAdjustedPitch(_ value: Double) -> some View { self }
    @available(macOS 12.0, *)
    nonisolated public func speechAnnouncementsQueued(_ value: Bool = true) -> some View { self }

    /// Se os links abertos nesta view preferem um navegador dentro do app. No mOS os links abrem no navegador do
    /// sistema, então a preferência não muda nada.
    @available(macOS 26.0, *)
    @MainActor @preconcurrency public func onOpenURL(prefersInApp: Bool) -> some View { self }
}

@available(macOS 26.0, *)
extension ToolbarContent {
    /// Se os itens dividem o fundo de vidro com os vizinhos. A barra do mOS desenha cada item sozinho.
    nonisolated public func sharedBackgroundVisibility(_ visibility: Visibility) -> some ToolbarContent {
        self
    }
}

// MARK: - ConcentricRectangle

/// Um retângulo cujos cantos acompanham os do contêiner. O mOS não informa a forma do contêiner à view, então o
/// canto concêntrico usa o raio mínimo pedido e o canto fixo usa o próprio raio.
@available(macOS 26.0, *)
public struct ConcentricRectangle: Shape, Animatable {
    var _cantos: (Edge.Corner.Style, Edge.Corner.Style, Edge.Corner.Style, Edge.Corner.Style)  // tl, tr, bl, br
    var _uniforme: Bool

    init(_ tl: Edge.Corner.Style, _ tr: Edge.Corner.Style, _ bl: Edge.Corner.Style, _ br: Edge.Corner.Style,
         uniforme: Bool = false) {
        _cantos = (tl, tr, bl, br)
        _uniforme = uniforme
    }

    public init() { self.init(.concentric, .concentric, .concentric, .concentric) }
    public init(corners: Edge.Corner.Style, isUniform: Bool = false) {
        self.init(corners, corners, corners, corners, uniforme: isUniform)
    }
    public init(topLeadingCorner: Edge.Corner.Style = .concentric, topTrailingCorner: Edge.Corner.Style = .concentric,
                bottomLeadingCorner: Edge.Corner.Style = .concentric, bottomTrailingCorner: Edge.Corner.Style = .concentric) {
        self.init(topLeadingCorner, topTrailingCorner, bottomLeadingCorner, bottomTrailingCorner)
    }
    public init(uniformTopCorners: Edge.Corner.Style = .concentric, uniformBottomCorners: Edge.Corner.Style = .concentric) {
        self.init(uniformTopCorners, uniformTopCorners, uniformBottomCorners, uniformBottomCorners)
    }
    public init(uniformLeadingCorners: Edge.Corner.Style = .concentric, uniformTrailingCorners: Edge.Corner.Style = .concentric) {
        self.init(uniformLeadingCorners, uniformTrailingCorners, uniformLeadingCorners, uniformTrailingCorners)
    }
    public init(uniformTopCorners: Edge.Corner.Style = .concentric, bottomLeadingCorner: Edge.Corner.Style = .concentric,
                bottomTrailingCorner: Edge.Corner.Style = .concentric) {
        self.init(uniformTopCorners, uniformTopCorners, bottomLeadingCorner, bottomTrailingCorner)
    }
    public init(uniformBottomCorners: Edge.Corner.Style = .concentric, topLeadingCorner: Edge.Corner.Style = .concentric,
                topTrailingCorner: Edge.Corner.Style = .concentric) {
        self.init(topLeadingCorner, topTrailingCorner, uniformBottomCorners, uniformBottomCorners)
    }
    public init(uniformLeadingCorners: Edge.Corner.Style = .concentric, topTrailingCorner: Edge.Corner.Style = .concentric,
                bottomTrailingCorner: Edge.Corner.Style = .concentric) {
        self.init(uniformLeadingCorners, topTrailingCorner, uniformLeadingCorners, bottomTrailingCorner)
    }
    public init(uniformTrailingCorners: Edge.Corner.Style = .concentric, topLeadingCorner: Edge.Corner.Style = .concentric,
                bottomLeadingCorner: Edge.Corner.Style = .concentric) {
        self.init(topLeadingCorner, uniformTrailingCorners, bottomLeadingCorner, uniformTrailingCorners)
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        let lim = min(rect.width, rect.height) / 2
        var r = [_cantos.0._raio, _cantos.1._raio, _cantos.2._raio, _cantos.3._raio].map { max(0, min($0, lim)) }
        if _uniforme, let m = r.max() { r = [m, m, m, m] }
        return UnevenRoundedRectangle(topLeadingRadius: r[0], bottomLeadingRadius: r[2], bottomTrailingRadius: r[3],
                                      topTrailingRadius: r[1], style: .continuous).path(in: rect)
    }

    public var animatableData: AnimatableData {
        get {
            AnimatableData(_v: [_cantos.0.animatableData, _cantos.1.animatableData,
                                _cantos.2.animatableData, _cantos.3.animatableData])
        }
        set {
            guard newValue._v.count == 4 else { return }
            _cantos.0.animatableData = newValue._v[0]
            _cantos.1.animatableData = newValue._v[1]
            _cantos.2.animatableData = newValue._v[2]
            _cantos.3.animatableData = newValue._v[3]
        }
    }

    /// Os raios dos quatro cantos, como vetor para a animação. O zero é vazio e vale como quatro zeros.
    public struct AnimatableData: Equatable, VectorArithmetic, Sendable {
        var _v: [Edge.Corner.Style.AnimatableData]

        static func _par(_ a: AnimatableData, _ b: AnimatableData,
                         _ f: (Edge.Corner.Style.AnimatableData, Edge.Corner.Style.AnimatableData) -> Edge.Corner.Style.AnimatableData) -> AnimatableData {
            let n = max(a._v.count, b._v.count)
            var out: [Edge.Corner.Style.AnimatableData] = []
            for i in 0..<n {
                out.append(f(i < a._v.count ? a._v[i] : .zero, i < b._v.count ? b._v[i] : .zero))
            }
            return AnimatableData(_v: out)
        }

        public mutating func scale(by rhs: Double) {
            for i in _v.indices { _v[i].scale(by: rhs) }
        }
        public var magnitudeSquared: Double { _v.reduce(0) { $0 + $1.magnitudeSquared } }
        public static var zero: AnimatableData { AnimatableData(_v: []) }
        public static func + (lhs: AnimatableData, rhs: AnimatableData) -> AnimatableData { _par(lhs, rhs, +) }
        public static func - (lhs: AnimatableData, rhs: AnimatableData) -> AnimatableData { _par(lhs, rhs, -) }
        public static func == (a: AnimatableData, b: AnimatableData) -> Bool { (a - b).magnitudeSquared == 0 }
    }
}
