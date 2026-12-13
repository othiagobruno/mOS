// mOS — modificadores do SwiftUICore da Apple que o upstream OpenSwiftUI não tem e que os apps embutem por @inlinable
// (o app monta o struct @frozen e chama modifier(_:), então o layout dos campos segue o da Apple):
//
// - _AnchorWritingModifier / anchorPreference(key:value:transform:): primitivo de verdade. Prepara a âncora com a
//   geometria da view (posição, tamanho e transformação animadas) e escreve a preferência, como o
//   _PreferenceWritingModifier faz com um valor fixo.
// - _FlipForRTLEffect / flipsForRightToLeftLayoutDirection(_:): espelha a view quando o ambiente é da direita para a
//   esquerda e o efeito está ligado.
// - _ColorMultiplyEffect / colorMultiply(_:): multiplica a cor por cima do conteúdo (o conteúdo vira a máscara).
// - EnvironmentValues.textContentType (String?, o NSTextContentType do macOS): só guarda o valor.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
package import OpenAttributeGraphShims
public import Foundation

// MARK: - _AnchorWritingModifier

@available(macOS 10.15, *)
@frozen
public struct _AnchorWritingModifier<AnchorValue, Key>: ViewModifier, MultiViewModifier, PrimitiveViewModifier
    where Key: PreferenceKey {
    public var anchor: Anchor<AnchorValue>.Source
    public var transform: (Anchor<AnchorValue>) -> Key.Value

    @inlinable
    public init(anchor: Anchor<AnchorValue>.Source, transform: @escaping (Anchor<AnchorValue>) -> Key.Value) {
        self.anchor = anchor
        self.transform = transform
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<Self>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        var newInputs = inputs
        newInputs.preferences.remove(Key.self)
        var outputs = body(_Graph(), newInputs)
        outputs.preferences.makePreferenceWriter(
            inputs: inputs.preferences,
            key: Key.self,
            value: Attribute(MOSAnchorWriter<AnchorValue, Key>(
                modifier: modifier.value,
                position: inputs.animatedPosition(),
                size: inputs.animatedCGSize(),
                transform: inputs.transform))
        )
        return outputs
    }
}

private struct MOSAnchorWriter<A, K>: Rule where K: PreferenceKey {
    @Attribute var modifier: _AnchorWritingModifier<A, K>
    @Attribute var position: CGPoint
    @Attribute var size: CGSize
    @Attribute var transform: ViewTransform

    var value: K.Value {
        let anchor = modifier.anchor.prepare(geometry: AnchorGeometry(
            position: $position, size: $size, transform: $transform))
        return modifier.transform(anchor)
    }
}

@available(macOS 10.15, *)
extension View {
    /// Escreve na preferência `key` um valor derivado da âncora `value` desta view.
    @inlinable
    public func anchorPreference<A, K>(key _: K.Type = K.self, value: Anchor<A>.Source,
                                       transform: @escaping (Anchor<A>) -> K.Value) -> some View where K: PreferenceKey {
        modifier(_AnchorWritingModifier<A, K>(anchor: value, transform: transform))
    }
}

// MARK: - _FlipForRTLEffect

@available(macOS 10.15, *)
@frozen
public struct _FlipForRTLEffect: ViewModifier, Equatable {
    public var isEnabled: Bool

    @inlinable
    public init(isEnabled: Bool) {
        self.isEnabled = isEnabled
    }

    public static func == (a: _FlipForRTLEffect, b: _FlipForRTLEffect) -> Bool { a.isEnabled == b.isEnabled }

    public func body(content: Content) -> some View {
        _MOSFlipForRTL(content: content, isEnabled: isEnabled)
    }
}

private struct _MOSFlipForRTL<C: View>: View {
    var content: C
    var isEnabled: Bool
    @Environment(\.layoutDirection) private var direction

    var body: some View {
        content.scaleEffect(x: isEnabled && direction == .rightToLeft ? -1 : 1, y: 1)
    }
}

@available(macOS 10.15, *)
extension View {
    /// Espelha a view na horizontal quando o layout é da direita para a esquerda.
    @inlinable
    public func flipsForRightToLeftLayoutDirection(_ enabled: Bool) -> some View {
        modifier(_FlipForRTLEffect(isEnabled: enabled))
    }
}

// MARK: - _ColorMultiplyEffect

@available(macOS 10.15, *)
@frozen
public struct _ColorMultiplyEffect: ViewModifier, Equatable {
    public var color: Color

    @inlinable
    public init(color: Color) {
        self.color = color
    }

    public static func == (a: _ColorMultiplyEffect, b: _ColorMultiplyEffect) -> Bool { a.color == b.color }

    public func body(content: Content) -> some View {
        content.overlay(color.blendMode(.multiply)).mask(content)
    }
}

@available(macOS 10.15, *)
extension View {
    /// Multiplica as cores da view pela cor dada.
    @inlinable
    public func colorMultiply(_ color: Color) -> some View {
        modifier(_ColorMultiplyEffect(color: color))
    }
}

// MARK: - textContentType

private struct MOSTextContentTypeKey: EnvironmentKey {
    static var defaultValue: String? { nil }
}

@available(macOS 11.0, *)
extension EnvironmentValues {
    /// O tipo de conteúdo dos campos de texto (o NSTextContentType do macOS). O mOS só guarda o valor.
    public var textContentType: String? {
        get { self[MOSTextContentTypeKey.self] }
        set { self[MOSTextContentTypeKey.self] = newValue }
    }
}
#endif
