// ABI da fatia 7 (SwiftUICore): tipos públicos do swiftinterface do SDK que o OpenSwiftUI não traz e um valor de
// ambiente que a Apple declara no módulo do EnvironmentValues. Os nomes e as assinaturas seguem o swiftinterface;
// os corpos são do mOS. Na Apple estes tipos moram no SwiftUICore com @_originallyDefinedIn SwiftUI, por isso o nome
// mangled é $s7SwiftUI... (o módulo usa -module-abi-name SwiftUI).
public import Foundation

// MARK: - EnvironmentValues.undoManager

/// O gerenciador de desfazer do processo: o mOS tem uma janela de hosting por app, então um só serve a todas as
/// views (no macOS é o da janela).
private let _mosUndoManager = NSUndoManager()

extension EnvironmentValues {
    /// O gerenciador de desfazer que as views usam para registrar e desfazer alterações.
    @available(macOS 10.15, *)
    public var undoManager: NSUndoManager? { _mosUndoManager }
}

// MARK: - SymbolColorRenderingMode

/// Como a cor de um símbolo é pintada: chapada ou em degradê. O mOS desenha os símbolos chapados; o valor guarda a
/// escolha.
@available(macOS 26.0, *)
public struct SymbolColorRenderingMode: Equatable, Sendable {
    let degrade: Bool
    public static let flat = SymbolColorRenderingMode(degrade: false)
    public static let gradient = SymbolColorRenderingMode(degrade: true)
    public static func == (a: SymbolColorRenderingMode, b: SymbolColorRenderingMode) -> Bool { a.degrade == b.degrade }
}

// MARK: - GlassEffectTransition

/// A transição de um efeito de vidro ao entrar ou sair: pela geometria casada, materializando ou sem animação.
@available(macOS 26.0, *)
public struct GlassEffectTransition: Sendable {
    enum Tipo: Sendable { case geometria, materializar, identidade }
    let tipo: Tipo
    public static var matchedGeometry: GlassEffectTransition { GlassEffectTransition(tipo: .geometria) }
    public static var materialize: GlassEffectTransition { GlassEffectTransition(tipo: .materializar) }
    public static var identity: GlassEffectTransition { GlassEffectTransition(tipo: .identidade) }
}

// MARK: - _ShapeSymmetricDifference

/// A diferença simétrica de duas formas (a área de uma ou de outra, mas não das duas). O Path do mOS ainda não tem
/// as operações booleanas: o caminho junta os dois contornos. Preenchido com a regra par-ímpar, a área comum fica
/// de fora e sobra a diferença simétrica (para formas que não se cortam a si mesmas); com a regra não-zero sai a
/// união.
@available(macOS 14.0, *)
@frozen public struct _ShapeSymmetricDifference<T, U>: Shape where T: Shape, U: Shape {
    @usableFromInline
    internal var lhs: T
    @usableFromInline
    internal var rhs: U
    @usableFromInline
    internal var eoFill: Bool

    @inlinable
    internal init(_ lhs: T, _ rhs: U, eoFill: Bool) {
        (self.lhs, self.rhs, self.eoFill) = (lhs, rhs, eoFill)
    }

    public func path(in r: CGRect) -> Path {
        var p = lhs.path(in: r)
        p.addPath(rhs.path(in: r))
        return p
    }

    public func sizeThatFits(_ p: ProposedViewSize) -> CGSize {
        let a = lhs.sizeThatFits(p)
        let b = rhs.sizeThatFits(p)
        return CGSize(width: max(a.width, b.width), height: max(a.height, b.height))
    }

    public typealias AnimatableData = AnimatablePair<T.AnimatableData, U.AnimatableData>

    public var animatableData: AnimatableData {
        get { AnimatablePair(lhs.animatableData, rhs.animatableData) }
        set {
            lhs.animatableData = newValue.first
            rhs.animatableData = newValue.second
        }
    }
}
