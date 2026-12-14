// ABI do SwiftUI (fatia 3): nomes que os .tbd do MacOSX.sdk exportam e o SwiftUI do mOS não tinha.
// As assinaturas saem do swiftinterface do SDK; os corpos são do mOS.
//
// Edge.Corner mora aqui, e não no core, de propósito: na Apple o tipo é declarado numa extensão de Edge
// e o nome mangled leva o contexto de extensão ($s7SwiftUI4EdgeOAAE6CornerO...). Uma extensão no módulo
// de UI (ABI SwiftUI) sobre o Edge do core reproduz esse contexto; no próprio core ele sumiria.
public import Foundation
public import OpenSwiftUICore
public import DeveloperToolsSupport

// MARK: - Edge.Corner

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Edge {
    public enum Corner: Int8, Hashable, CaseIterable, Sendable {
        case topLeading, topTrailing, bottomLeading, bottomTrailing

        public struct Set: OptionSet, Hashable, Sendable {
            public typealias Element = Edge.Corner.Set
            public let rawValue: Int8
            public init(rawValue: Int8) { self.rawValue = rawValue }

            public static let none: Edge.Corner.Set = []
            public static let topLeading = Edge.Corner.Set(.topLeading)
            public static let topTrailing = Edge.Corner.Set(.topTrailing)
            public static let bottomLeading = Edge.Corner.Set(.bottomLeading)
            public static let bottomTrailing = Edge.Corner.Set(.bottomTrailing)
            public static let all: Edge.Corner.Set = [.topLeading, .topTrailing, .bottomLeading, .bottomTrailing]
            public static let leading: Edge.Corner.Set = [.topLeading, .bottomLeading]
            public static let trailing: Edge.Corner.Set = [.topTrailing, .bottomTrailing]
            public static let bottom: Edge.Corner.Set = [.bottomLeading, .bottomTrailing]
            public static let top: Edge.Corner.Set = [.topLeading, .topTrailing]

            public init(_ corner: Edge.Corner) { self.init(rawValue: 1 << corner.rawValue) }
            public func contains(_ corner: Edge.Corner) -> Bool { contains(Edge.Corner.Set(corner)) }
        }
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Edge.Corner: CustomDebugStringConvertible {
    public var debugDescription: String {
        switch self {
        case .topLeading: return "topLeading"
        case .topTrailing: return "topTrailing"
        case .bottomLeading: return "bottomLeading"
        case .bottomTrailing: return "bottomTrailing"
        }
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Edge.Corner.Set: CustomDebugStringConvertible {
    public var debugDescription: String {
        let nomes = Edge.Corner.allCases.filter { contains($0) }.map { "." + $0.debugDescription }
        return "[" + nomes.joined(separator: ", ") + "]"
    }
}

extension Edge.Corner {
    /// Estilo de um canto: raio fixo ou concêntrico ao contêiner, com um mínimo opcional.
    /// A Apple não publica o leiaute; aqui o concêntrico guarda só o raio mínimo já resolvido
    /// (um mínimo concêntrico aninhado herda o mínimo dele).
    @available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
    public struct Style: Sendable, Hashable, Equatable, Animatable {
        internal var _concentrico: Bool
        internal var _raio: CGFloat     // raio fixo, ou o mínimo do concêntrico (0 = sem mínimo)

        internal init(_concentrico: Bool, _raio: CGFloat) {
            self._concentrico = _concentrico
            self._raio = _raio
        }

        public static func fixed(_ radius: CGFloat) -> Edge.Corner.Style {
            Style(_concentrico: false, _raio: radius)
        }

        public static var concentric: Edge.Corner.Style {
            Style(_concentrico: true, _raio: 0)
        }

        public static func concentric(minimum: Edge.Corner.Style? = nil) -> Edge.Corner.Style {
            Style(_concentrico: true, _raio: minimum?._raio ?? 0)
        }

        public var animatableData: Edge.Corner.Style.AnimatableData {
            get { AnimatableData(_raio: Double(_raio)) }
            set { _raio = CGFloat(newValue._raio) }
        }

        public struct AnimatableData: VectorArithmetic, Sendable {
            internal var _raio: Double

            internal init(_raio: Double) { self._raio = _raio }

            public static func - (lhs: Edge.Corner.Style.AnimatableData, rhs: Edge.Corner.Style.AnimatableData) -> Edge.Corner.Style.AnimatableData {
                AnimatableData(_raio: lhs._raio - rhs._raio)
            }
            public static func + (lhs: Edge.Corner.Style.AnimatableData, rhs: Edge.Corner.Style.AnimatableData) -> Edge.Corner.Style.AnimatableData {
                AnimatableData(_raio: lhs._raio + rhs._raio)
            }
            public mutating func scale(by rhs: Double) { _raio *= rhs }
            public var magnitudeSquared: Double { _raio * _raio }
            public static var zero: Edge.Corner.Style.AnimatableData { AnimatableData(_raio: 0) }
            public static func == (a: Edge.Corner.Style.AnimatableData, b: Edge.Corner.Style.AnimatableData) -> Bool {
                a._raio == b._raio
            }
        }

        public static func == (a: Edge.Corner.Style, b: Edge.Corner.Style) -> Bool {
            a._concentrico == b._concentrico && a._raio == b._raio
        }
        public func hash(into hasher: inout Hasher) {
            hasher.combine(_concentrico)
            hasher.combine(_raio)
        }
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Edge.Corner.Style: ExpressibleByFloatLiteral {
    public typealias FloatLiteralType = Float
    public init(floatLiteral value: Edge.Corner.Style.FloatLiteralType) {
        self.init(_concentrico: false, _raio: CGFloat(value))
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension Edge.Corner.Style: ExpressibleByIntegerLiteral {
    public typealias IntegerLiteralType = Int
    public init(integerLiteral value: Edge.Corner.Style.IntegerLiteralType) {
        self.init(_concentrico: false, _raio: CGFloat(value))
    }
}

// MARK: - SidebarRowSize

@available(macOS 14.0, *)
public enum SidebarRowSize: Sendable {
    case small
    case medium
    case large

    public static func == (a: SidebarRowSize, b: SidebarRowSize) -> Bool {
        switch (a, b) {
        case (.small, .small), (.medium, .medium), (.large, .large): return true
        default: return false
        }
    }
}

@available(macOS 14.0, *)
extension SidebarRowSize: Hashable {
    public func hash(into hasher: inout Hasher) {
        switch self {
        case .small: hasher.combine(0)
        case .medium: hasher.combine(1)
        case .large: hasher.combine(2)
        }
    }
}

// MARK: - PresentationAdaptation

/// Como uma apresentação (folha, popover) se adapta a um tamanho compacto. No Mac a apresentação
/// sai sempre como foi pedida; o valor só é guardado.
@available(macOS 13.3, *)
public struct PresentationAdaptation: Sendable {
    internal var _tipo: UInt8
    internal init(_tipo: UInt8) { self._tipo = _tipo }

    public static var automatic: PresentationAdaptation { .init(_tipo: 0) }
    public static var none: PresentationAdaptation { .init(_tipo: 1) }
    public static var popover: PresentationAdaptation { .init(_tipo: 2) }
    public static var sheet: PresentationAdaptation { .init(_tipo: 3) }
    public static var fullScreenCover: PresentationAdaptation { .init(_tipo: 4) }
}

// MARK: - WindowManagerRole

@available(macOS 15.0, *)
public struct WindowManagerRole: Sendable {
    internal var _tipo: UInt8
    internal init(_tipo: UInt8) { self._tipo = _tipo }

    public static let automatic = WindowManagerRole(_tipo: 0)
    public static let principal = WindowManagerRole(_tipo: 1)
    public static let associated = WindowManagerRole(_tipo: 2)
}

// MARK: - TabPlacement, AdaptableTabBarPlacement, TabSectionExpansion

@available(macOS 15.0, *)
public struct TabPlacement: Hashable {
    internal var _tipo: UInt8
    internal init(_tipo: UInt8) { self._tipo = _tipo }

    public static let automatic = TabPlacement(_tipo: 0)
    public static let pinned = TabPlacement(_tipo: 1)
    public static let sidebarOnly = TabPlacement(_tipo: 2)

    public static func == (a: TabPlacement, b: TabPlacement) -> Bool { a._tipo == b._tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_tipo) }
}

@available(macOS 15.0, *)
public struct AdaptableTabBarPlacement: Hashable {
    internal var _tipo: UInt8
    internal init(_tipo: UInt8) { self._tipo = _tipo }

    public static let automatic = AdaptableTabBarPlacement(_tipo: 0)
    public static let tabBar = AdaptableTabBarPlacement(_tipo: 1)
    public static let sidebar = AdaptableTabBarPlacement(_tipo: 2)

    public static func == (a: AdaptableTabBarPlacement, b: AdaptableTabBarPlacement) -> Bool { a._tipo == b._tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_tipo) }
}

@available(macOS 15.0, *)
public struct TabSectionExpansion: Sendable, Hashable {
    internal var _tipo: UInt8
    internal init(_tipo: UInt8) { self._tipo = _tipo }

    public static let automatic = TabSectionExpansion(_tipo: 0)
    public static let expanded = TabSectionExpansion(_tipo: 1)
    public static let collapsed = TabSectionExpansion(_tipo: 2)

    public static func == (a: TabSectionExpansion, b: TabSectionExpansion) -> Bool { a._tipo == b._tipo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_tipo) }
}

// MARK: - ScrollTransitionPhase

@available(macOS 14.0, *)
@frozen public enum ScrollTransitionPhase {
    case topLeading
    case identity
    case bottomTrailing

    /// Verdadeiro quando a view está inteira dentro da área visível.
    public var isIdentity: Bool { self == .identity }

    /// -1 antes da área visível, 0 dentro dela, 1 depois.
    public var value: Double {
        switch self {
        case .topLeading: return -1
        case .identity: return 0
        case .bottomTrailing: return 1
        }
    }

    public static func == (a: ScrollTransitionPhase, b: ScrollTransitionPhase) -> Bool {
        switch (a, b) {
        case (.topLeading, .topLeading), (.identity, .identity), (.bottomTrailing, .bottomTrailing): return true
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(value)
    }
}

@available(macOS 14.0, *)
extension ScrollTransitionPhase: Equatable {}
@available(macOS 14.0, *)
extension ScrollTransitionPhase: Hashable {}
@available(macOS 14.0, *)
extension ScrollTransitionPhase: BitwiseCopyable {}

// MARK: - SquareAzimuth (visionOS; no Mac os nomes existem e o valor funciona igual)

@available(macOS 15.0, *)
@frozen public enum SquareAzimuth: CaseIterable, Sendable {
    case front
    case right
    case back
    case left

    /// O lado mais próximo do azimute dado (0° = frente, crescendo no sentido horário visto de cima).
    public init(closestToAzimuth azimuth: Angle) {
        var g = azimuth.degrees.truncatingRemainder(dividingBy: 360)
        if g < 0 { g += 360 }
        switch Int(((g + 45) / 90).rounded(.down)) % 4 {
        case 0: self = .front
        case 1: self = .right
        case 2: self = .back
        default: self = .left
        }
    }

    @frozen public struct Set: OptionSet {
        public typealias Element = SquareAzimuth.Set
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }

        public static let front = SquareAzimuth.Set(.front)
        public static let right = SquareAzimuth.Set(.right)
        public static let back = SquareAzimuth.Set(.back)
        public static let left = SquareAzimuth.Set(.left)
        public static let all: SquareAzimuth.Set = [.front, .right, .back, .left]

        public init(_ e: SquareAzimuth) { self.init(rawValue: 1 << e._indice) }
        public func contains(_ e: SquareAzimuth) -> Bool { contains(SquareAzimuth.Set(e)) }
    }

    internal var _indice: Int {
        switch self {
        case .front: return 0
        case .right: return 1
        case .back: return 2
        case .left: return 3
        }
    }

    public static func == (a: SquareAzimuth, b: SquareAzimuth) -> Bool { a._indice == b._indice }

    nonisolated public static var allCases: [SquareAzimuth] { [.front, .right, .back, .left] }

    public func hash(into hasher: inout Hasher) { hasher.combine(_indice) }
}

@available(macOS 15.0, *)
extension SquareAzimuth: Equatable {}
@available(macOS 15.0, *)
extension SquareAzimuth: Hashable {}
@available(macOS 15.0, *)
extension SquareAzimuth: BitwiseCopyable {}
@available(macOS 15.0, *)
extension SquareAzimuth.Set: Sendable {}
@available(macOS 15.0, *)
extension SquareAzimuth.Set: BitwiseCopyable {}

// MARK: - PointerStyle

/// O cursor do ponteiro sobre uma view. O mOS guarda o pedido; o cursor do sistema é o do window server.
@available(macOS 15.0, *)
public struct PointerStyle: Sendable {
    internal enum _Tipo: Sendable {
        case padrao
        case sistema(UInt8)
        case redimColuna(Int8)
        case redimLinha(Int8)
        case imagem(UnitPoint)
        case forma(CGSize, Bool)
    }
    internal var _tipo: _Tipo
    internal init(_tipo: _Tipo) { self._tipo = _tipo }

    public static let `default` = PointerStyle(_tipo: .padrao)
    public static let horizontalText = PointerStyle(_tipo: .sistema(1))
    public static let verticalText = PointerStyle(_tipo: .sistema(2))
    public static let rectSelection = PointerStyle(_tipo: .sistema(3))
    public static let grabIdle = PointerStyle(_tipo: .sistema(4))
    public static let grabActive = PointerStyle(_tipo: .sistema(5))
    public static let link = PointerStyle(_tipo: .sistema(6))
    public static let zoomIn = PointerStyle(_tipo: .sistema(7))
    public static let zoomOut = PointerStyle(_tipo: .sistema(8))
    public static let columnResize = PointerStyle(_tipo: .redimColuna(HorizontalDirection.Set.all.rawValue))
    public static func columnResize(directions: HorizontalDirection.Set) -> PointerStyle {
        PointerStyle(_tipo: .redimColuna(directions.rawValue))
    }
    public static let rowResize = PointerStyle(_tipo: .redimLinha(VerticalDirection.Set.all.rawValue))
    public static func rowResize(directions: VerticalDirection.Set) -> PointerStyle {
        PointerStyle(_tipo: .redimLinha(directions.rawValue))
    }
    public static func image(_ image: Image, hotSpot: UnitPoint) -> PointerStyle {
        PointerStyle(_tipo: .imagem(hotSpot))
    }
    public static func image(_ resource: ImageResource, hotSpot: UnitPoint) -> PointerStyle {
        PointerStyle(_tipo: .imagem(hotSpot))
    }
    public static func shape(_ shape: some Shape, eoFill: Bool = false, size: CGSize) -> PointerStyle {
        PointerStyle(_tipo: .forma(size, eoFill))
    }
}

// MARK: - RoundedBorderTextEditorStyle

/// O editor com borda arredondada. No mOS é o visual com borda do TextEditor (o oposto do .plain).
@available(macOS 14.0, *)
nonisolated public struct RoundedBorderTextEditorStyle: TextEditorStyle {
    nonisolated public func makeBody(configuration: RoundedBorderTextEditorStyle.Configuration) -> some View {
        EmptyView()
    }
    nonisolated public init() {}
}

// MARK: - TouchBarItemPresence

/// Como um item entra na Touch Bar: obrigatório, presente por padrão ou opcional, com o identificador dele.
@available(macOS 10.15, *)
public enum TouchBarItemPresence: Sendable {
    case required(_: String)
    case `default`(_: String)
    case optional(_: String)
}
