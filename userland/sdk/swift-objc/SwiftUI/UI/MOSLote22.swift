// mOS: lote 22 do SwiftUI. O anfitrião de prévias do Xcode (_PreviewHost), o estado de expansão das listas, o
// estilo de preenchimento antigo do sistema, o texto escalado simétrico e os gestos de lápis com o nome do SDK.
public import Foundation
public import Combine
public import OpenSwiftUICore

// MARK: - _PreviewHost

/// O anfitrião que o Xcode usa para desenhar prévias. O mOS não roda o Xcode: o anfitrião guarda o conteúdo e o
/// ambiente e avisa quem observa. A lista de prévias fica vazia.
@available(macOS 10.15, *)
public class _PreviewHost: ObservableObject {
    final public let objectWillChange = PassthroughSubject<Void, Never>()
    public var environment: EnvironmentValues = EnvironmentValues() { didSet { objectWillChange.send() } }
    public var focusedValues: FocusedValues = FocusedValues() { didSet { objectWillChange.send() } }
    internal var _conteudo: AnyView?
    internal var _provedor: Any.Type?

    internal init() {}

    public static func makeHost(providerType: any Any.Type) -> _PreviewHost? {
        guard providerType is any PreviewProvider.Type else { return nil }
        let host = _PreviewHost()
        host._provedor = providerType
        return host
    }

    public static func makeHost<T>(content: T) -> _PreviewHost where T: View {
        let host = _PreviewHost()
        host._conteudo = AnyView(content)
        return host
    }

    final public func updateContent<T>(_ content: T) where T: View {
        _conteudo = AnyView(content)
        objectWillChange.send()
    }

    public func invalidatePreviews() { objectWillChange.send() }
    public func invalidateEverything() { objectWillChange.send() }

    public var previews: [_Preview] { [] }
}

// MARK: - estado de expansão (lista com filhos)

@available(macOS 15.0, *)
@usableFromInline
internal enum ExpansionState: CustomStringConvertible, Hashable {
    case expanded
    case collapsed
    case unspecified

    @usableFromInline
    internal var description: String {
        switch self {
        case .expanded: "expanded"
        case .collapsed: "collapsed"
        case .unspecified: "unspecified"
        }
    }
}

// MARK: - preenchimento do sistema (antigo)

@available(macOS, introduced: 10.15, deprecated: 13.0, message: "Use `HierarchicalShapeStyle` instead.")
public struct _SystemShapeStyle: ShapeStyle {
    internal let nivel: Int

    public static var primaryFill: _SystemShapeStyle { _SystemShapeStyle(nivel: 0) }
    public static var secondaryFill: _SystemShapeStyle { _SystemShapeStyle(nivel: 1) }
    public static var tertiaryFill: _SystemShapeStyle { _SystemShapeStyle(nivel: 2) }
    public static var quaternaryFill: _SystemShapeStyle { _SystemShapeStyle(nivel: 3) }

    /// O preenchimento do macOS: o cinza do sistema com a opacidade de cada nível.
    public func resolve(in environment: EnvironmentValues) -> Color.Resolved {
        let opacidade: [Float] = [0.10, 0.08, 0.05, 0.03]
        return Color.gray.opacity(Double(opacidade[min(max(nivel, 0), 3)])).resolve(in: environment)
    }
}

// MARK: - texto escalado como a referência

/// Desenha `source` no tamanho que caberia `reference`: o mOS mede o texto da fonte e mostra a fonte por cima de
/// uma cópia invisível da referência, que dá o tamanho.
@available(macOS 10.15, *)
public struct _SymmetricallyScaledText: View {
    public var source: Text
    public var reference: Text

    nonisolated public init(source: Text, reference: Text) {
        self.source = source
        self.reference = reference
    }

    public var body: some View {
        reference.hidden().overlay(source.lineLimit(1).minimumScaleFactor(0.1))
    }
}

// MARK: - lápis

@available(macOS 14.5, *)
public struct PencilSqueezeGestureValue: Hashable {
    public let hoverPose: PencilHoverPose?
}

@available(macOS 14.5, *)
public struct PencilDoubleTapGestureValue: Hashable {
    public let hoverPose: PencilHoverPose?
}

@available(macOS 14.5, *)
@frozen
public enum PencilSqueezeGesturePhase: Equatable {
    case active(PencilSqueezeGestureValue)
    case ended(PencilSqueezeGestureValue)
    case failed
}

@available(macOS 14.5, *)
extension View {
    /// O mOS não tem lápis: a ação nunca é chamada.
    nonisolated public func onPencilDoubleTap(perform action: @escaping (_ value: PencilDoubleTapGestureValue) -> Void) -> some View { self }
    /// O mOS não tem lápis: a ação nunca é chamada.
    nonisolated public func onPencilSqueeze(perform action: @escaping (_ phase: PencilSqueezeGesturePhase) -> Void) -> some View { self }
}
