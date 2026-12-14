// ABI da fatia 2 (módulo do core): tipos e membros da API pública do SwiftUICore que faltavam no mOS. Os nomes e as
// assinaturas seguem o SwiftUICore.swiftinterface do MacOSX.sdk; os corpos são do mOS. Membros de tipos do core
// moram aqui porque, declarados no módulo de UI, ganhariam contexto de extensão no nome mangled.
package import OpenAttributeGraphShims
public import Foundation

// MARK: - Guias de alinhamento do separador de linha de lista

private enum _MOSListRowSeparatorLeadingID: AlignmentID {
    // sem guia explícita, o separador começa na borda inicial da linha
    static func defaultValue(in d: ViewDimensions) -> CGFloat { d[HorizontalAlignment.leading] }
}

private enum _MOSListRowSeparatorTrailingID: AlignmentID {
    static func defaultValue(in d: ViewDimensions) -> CGFloat { d[HorizontalAlignment.trailing] }
}

@available(macOS 13.0, *)
extension HorizontalAlignment {
    /// Onde começa o separador de uma linha de lista; a linha pode mudar com `alignmentGuide`.
    public static var listRowSeparatorLeading: HorizontalAlignment { HorizontalAlignment(_MOSListRowSeparatorLeadingID.self) }
    /// Onde termina o separador de uma linha de lista.
    public static var listRowSeparatorTrailing: HorizontalAlignment { HorizontalAlignment(_MOSListRowSeparatorTrailingID.self) }
}

// MARK: - Estilo de preenchimento

/// O estilo de preenchimento atual: desenha com o estilo de primeiro plano do ambiente.
@available(macOS 14.0, *)
@frozen public struct FillShapeStyle: ShapeStyle {
    @inlinable public init() {}
    public func _apply(to shape: inout _ShapeStyle_Shape) {
        ForegroundStyle()._apply(to: &shape)
    }
    public typealias Resolved = Never
}

// MARK: - União de formas

/// A união de duas formas. O caminho junta os dois contornos; com a regra de preenchimento não nula (a padrão das
/// formas, que o SwiftUI desenha no mesmo sentido), a área preenchida é a união das duas.
@available(macOS 14.0, *)
@frozen public struct _ShapeUnion<T, U>: Shape where T: Shape, U: Shape {
    @usableFromInline internal var lhs: T
    @usableFromInline internal var rhs: U
    @usableFromInline internal var eoFill: Bool

    @inlinable internal init(_ lhs: T, _ rhs: U, eoFill: Bool) {
        (self.lhs, self.rhs, self.eoFill) = (lhs, rhs, eoFill)
    }

    nonisolated public func path(in r: CGRect) -> Path {
        var p = lhs.path(in: r)
        p.addPath(rhs.path(in: r))
        return p
    }

    nonisolated public func sizeThatFits(_ p: ProposedViewSize) -> CGSize {
        let a = lhs.sizeThatFits(p)
        let b = rhs.sizeThatFits(p)
        return CGSize(width: max(a.width, b.width), height: max(a.height, b.height))
    }

    public typealias AnimatableData = AnimatablePair<T.AnimatableData, U.AnimatableData>

    nonisolated public var animatableData: AnimatableData {
        get { AnimatablePair(lhs.animatableData, rhs.animatableData) }
        set {
            lhs.animatableData = newValue.first
            rhs.animatableData = newValue.second
        }
    }
}

// MARK: - Dobradiça do aparelho

/// Estado da dobradiça de um aparelho dobrável. O Mac não tem dobradiça; o tipo existe para o nome resolver.
@available(macOS 26.0, *)
public struct DeviceHinge: Hashable, Sendable {
    public var status: DeviceHinge.Status
    public var angle: Angle

    init(status: DeviceHinge.Status, angle: Angle) {
        self.status = status
        self.angle = angle
    }
}

@available(macOS 26.0, *)
extension DeviceHinge {
    public struct Status: Hashable, Sendable {
        let valor: UInt8
        public static var closed: DeviceHinge.Status { Status(valor: 0) }
        public static var partiallyOpen: DeviceHinge.Status { Status(valor: 1) }
        public static var fullyOpen: DeviceHinge.Status { Status(valor: 2) }
        public static func == (a: DeviceHinge.Status, b: DeviceHinge.Status) -> Bool { a.valor == b.valor }
        public func hash(into hasher: inout Hasher) { hasher.combine(valor) }
    }
}

/// O que a cena sabe da dobradiça: nil quando o aparelho não dobra (sempre, no Mac).
@available(macOS 26.0, *)
public struct DeviceHingeContext: Equatable, Sendable {
    public var hinge: DeviceHinge?
    init(hinge: DeviceHinge?) { self.hinge = hinge }
}

// MARK: - Chave de alinhamento em profundidade

/// Identidade de uma guia de alinhamento em profundidade (visionOS). Compara pela ordem de criação.
@available(macOS 15.0, *)
public struct DepthAlignmentKey: Hashable, Comparable, Sendable {
    let bits: UInt
    public static func < (lhs: DepthAlignmentKey, rhs: DepthAlignmentKey) -> Bool { lhs.bits < rhs.bits }
}

// MARK: - Recorte da rolagem

/// Recorta o conteúdo rolável na forma dada enquanto `isEnabled` vale; desligado, não recorta.
@available(macOS 15.0, *)
@frozen public struct _EnabledScrollClipEffect<ClipShape>: ViewModifier, Animatable where ClipShape: Shape {
    public var shape: ClipShape
    public var isEnabled: Bool

    @inlinable public init(shape: ClipShape, isEnabled: Bool) {
        self.shape = shape
        self.isEnabled = isEnabled
    }

    public var animatableData: ClipShape.AnimatableData {
        get { shape.animatableData }
        set { shape.animatableData = newValue }
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_EnabledScrollClipEffect<ClipShape>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        makeRendererEffect(effect: modifier, inputs: inputs, body: body)
    }

    public typealias AnimatableData = ClipShape.AnimatableData
    public typealias Body = Never
}

@available(macOS 15.0, *)
extension _EnabledScrollClipEffect: Sendable {}

@available(macOS 15.0, *)
extension _EnabledScrollClipEffect: RendererEffect {
    package func effectValue(size: CGSize) -> DisplayList.Effect {
        guard isEnabled else { return .identity }
        return .clip(shape.effectivePath(in: CGRect(origin: .zero, size: size)), FillStyle())
    }
}

// MARK: - Efeito de fundo (backdrop)

/// Põe uma view atrás do conteúdo, do tamanho dele. O mOS monta como o `_BackgroundModifier` centrado.
@available(macOS 11.0, *)
@frozen public struct _BackdropEffect<Backdrop> where Backdrop: View {
    @usableFromInline internal var backdrop: Backdrop

    @inlinable internal init(backdrop: Backdrop) {
        self.backdrop = backdrop
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_BackdropEffect<Backdrop>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        let fundo = Attribute(_MOSBackdropComoFundo<Backdrop>(efeito: modifier.value))
        return _BackgroundModifier<Backdrop>._makeView(modifier: _GraphValue(fundo), inputs: inputs, body: body)
    }

    public typealias Body = Never
}

@available(macOS 11.0, *)
extension _BackdropEffect: ViewModifier, MultiViewModifier, PrimitiveViewModifier {}

private struct _MOSBackdropComoFundo<Backdrop>: Rule, AsyncAttribute where Backdrop: View {
    @Attribute var efeito: _BackdropEffect<Backdrop>
    var value: _BackgroundModifier<Backdrop> { _BackgroundModifier(background: efeito.backdrop) }
}

// MARK: - Host de views arquivadas

/// Configuração de URL que o delegado de um host de views arquivadas devolve.
@available(macOS 26.0, *)
public struct _ArchivedViewHostDelegate_URLConfiguration {
    public var url: URL
    public var isSensitive: Bool
    public init(url: URL, isSensitive: Bool = false) {
        self.url = url
        self.isSensitive = isSensitive
    }
}

@available(macOS 26.0, *)
extension _ArchivedViewHostDelegate_URLConfiguration: Sendable {}
