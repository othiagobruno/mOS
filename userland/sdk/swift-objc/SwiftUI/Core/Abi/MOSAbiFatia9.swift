// mOS — fatia 9 da ABI do SwiftUICore: tipos públicos do swiftinterface do SDK que o núcleo não tinha.
// Os nomes e as assinaturas seguem o swiftinterface; os corpos são do mOS. Mora no core porque os tipos e os membros
// declarados no módulo de UI ganhariam contexto de extensão no nome mangled.
public import Foundation

// MARK: - RectangleCornerInsets

@inline(__always) private func _mosIgual(_ a: CGSize, _ b: CGSize) -> Bool { a.width == b.width && a.height == b.height }
@inline(__always) private func _mosIgual(_ a: CGRect, _ b: CGRect) -> Bool {
    a.origin.x == b.origin.x && a.origin.y == b.origin.y && _mosIgual(a.size, b.size)
}

/// Os quatro raios de canto de um retângulo, um `CGSize` por canto.
@frozen
public struct RectangleCornerInsets: Hashable, Sendable {
    public var topLeading: CGSize
    public var topTrailing: CGSize
    public var bottomLeading: CGSize
    public var bottomTrailing: CGSize

    public init() {
        topLeading = CGSize(width: 0, height: 0)
        topTrailing = CGSize(width: 0, height: 0)
        bottomLeading = CGSize(width: 0, height: 0)
        bottomTrailing = CGSize(width: 0, height: 0)
    }

    public init(topLeading: CGSize, topTrailing: CGSize, bottomLeading: CGSize, bottomTrailing: CGSize) {
        self.topLeading = topLeading
        self.topTrailing = topTrailing
        self.bottomLeading = bottomLeading
        self.bottomTrailing = bottomTrailing
    }

    public static func == (a: RectangleCornerInsets, b: RectangleCornerInsets) -> Bool {
        _mosIgual(a.topLeading, b.topLeading) && _mosIgual(a.topTrailing, b.topTrailing)
            && _mosIgual(a.bottomLeading, b.bottomLeading) && _mosIgual(a.bottomTrailing, b.bottomTrailing)
    }

    public func hash(into hasher: inout Hasher) {
        for s in [topLeading, topTrailing, bottomLeading, bottomTrailing] {
            hasher.combine(s.width)
            hasher.combine(s.height)
        }
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

// MARK: - ReservedRegion

/// Uma região da janela reservada pelo sistema (oclusão ou divisão). No mOS nenhuma região é reservada pelo sistema;
/// o tipo existe para que o app compile e compare os valores que receber.
public struct ReservedRegion: Equatable, Hashable, Identifiable, Sendable {
    public struct ID: Hashable, Sendable {
        let valor: Int

        public static func == (a: ID, b: ID) -> Bool { a.valor == b.valor }
        public func hash(into hasher: inout Hasher) { hasher.combine(valor) }
        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }

    public struct Kind: Hashable, Sendable {
        let valor: Int

        public static var occlusion: Kind { Kind(valor: 0) }
        public static var division: Kind { Kind(valor: 1) }

        public static func == (a: Kind, b: Kind) -> Bool { a.valor == b.valor }
        public func hash(into hasher: inout Hasher) { hasher.combine(valor) }
        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }

    @frozen
    public struct QueryOptions: OptionSet, Equatable, Hashable {
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public static var includeInactive: QueryOptions { QueryOptions(rawValue: 1) }
        public typealias ArrayLiteralElement = QueryOptions
        public typealias Element = QueryOptions
        public typealias RawValue = Int
    }

    let _id: ID
    let _kind: Kind
    let _frame: CGRect
    let _margins: EdgeInsets
    let _isActive: Bool

    init(id: Int, kind: Kind, frame: CGRect, margins: EdgeInsets, isActive: Bool) {
        _id = ID(valor: id)
        _kind = kind
        _frame = frame
        _margins = margins
        _isActive = isActive
    }

    public var id: ID { _id }
    public var kind: Kind { _kind }
    public var frame: CGRect { _frame }
    public var margins: EdgeInsets { _margins }
    public var isActive: Bool { _isActive }

    public static func == (a: ReservedRegion, b: ReservedRegion) -> Bool {
        a._id == b._id && a._kind == b._kind && _mosIgual(a._frame, b._frame) && a._isActive == b._isActive
            && a._margins.top == b._margins.top && a._margins.leading == b._margins.leading
            && a._margins.bottom == b._margins.bottom && a._margins.trailing == b._margins.trailing
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_id)
        hasher.combine(_kind)
        hasher.combine(_isActive)
    }

    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension ReservedRegion.ID: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { "ReservedRegion.ID(\(valor))" }
    public var debugDescription: String { description }
    public var customMirror: Mirror { Mirror(self, children: ["value": valor]) }
}

extension ReservedRegion.Kind: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { valor == 0 ? "occlusion" : "division" }
    public var debugDescription: String { "ReservedRegion.Kind.\(description)" }
    public var customMirror: Mirror { Mirror(self, children: [], displayStyle: .enum) }
}

extension ReservedRegion: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { "ReservedRegion(id: \(_id), kind: \(_kind), frame: \(_frame), active: \(_isActive))" }
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: ["id": _id, "kind": _kind, "frame": _frame, "isActive": _isActive])
    }
}

// MARK: - Transaction.isContinuous

private struct _MOSTransacaoContinuaKey: TransactionKey {
    static var defaultValue: Bool { false }
}

extension Transaction {
    /// Se a transação faz parte de uma interação contínua (um arrasto, por exemplo), em que o app pode evitar
    /// trabalho caro até a interação terminar.
    public var isContinuous: Bool {
        get { self[_MOSTransacaoContinuaKey.self] }
        set { self[_MOSTransacaoContinuaKey.self] = newValue }
    }
}

// MARK: - ContentMarginGuide

/// Uma guia de margem de conteúdo. A guia `container` corresponde às margens do contêiner.
public struct ContentMarginGuide {
    let raw: Int
}

extension ContentMarginGuide {
    public static var container: ContentMarginGuide { ContentMarginGuide(raw: 0) }
}

// MARK: - _AccessibilityIgnoresInvertColorsViewModifier

/// Marca o conteúdo para não ser invertido pelo "inverter cores" da acessibilidade. O mOS não tem inversão de cores
/// inteligente: o modificador repassa o conteúdo sem mudança.
@frozen
public struct _AccessibilityIgnoresInvertColorsViewModifier {
    public var active: Bool
    @inlinable nonisolated public init(active: Bool) { self.active = active }

    public static func _makeView(modifier: _GraphValue<_AccessibilityIgnoresInvertColorsViewModifier>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        body(_Graph(), inputs)
    }

    public typealias Body = Never
}

extension _AccessibilityIgnoresInvertColorsViewModifier: ViewModifier, MultiViewModifier, PrimitiveViewModifier {}
extension _AccessibilityIgnoresInvertColorsViewModifier: Sendable {}
