// mOS — leitura de preferências e âncoras do SwiftUICore que o OpenSwiftUI ainda não tem: anchorPreference,
// transformAnchorPreference, overlayPreferenceValue, backgroundPreferenceValue e o par _DelayedPreferenceView /
// _PreferenceReadingView por trás de `PreferenceKey._delay`. Mesma forma do SDK (macOS 26, SwiftUICore.swiftinterface).
//
// Como funciona: a view que lê uma preferência precisa do valor que as views de dentro dela escrevem. O grafo de
// atributos resolve isso com um atributo indireto: ele nasce apontando para o valor padrão da chave, o conteúdo é
// montado pedindo a chave nos inputs, e depois o indireto passa a apontar para a saída da chave do conteúdo. Quem lê
// (a camada de overlay/fundo, ou o `_PreferenceReadingView`) depende do indireto e é refeito quando o valor muda.
package import OpenAttributeGraphShims
package import Foundation

// MARK: - Âncoras

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _AnchorWritingModifier<AnchorValue, Key>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Key: PreferenceKey {
    public var anchor: Anchor<AnchorValue>.Source
    public var transform: (Anchor<AnchorValue>) -> Key.Value

    @inlinable
    nonisolated public init(anchor: Anchor<AnchorValue>.Source, transform: @escaping (Anchor<AnchorValue>) -> Key.Value) {
        self.anchor = anchor
        self.transform = transform
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_AnchorWritingModifier<AnchorValue, Key>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        var newInputs = inputs
        newInputs.preferences.remove(Key.self)
        var outputs = body(_Graph(), newInputs)
        guard inputs.preferences.contains(Key.self) else {
            return outputs
        }
        let writer = Attribute(MOSAnchorWriter<AnchorValue, Key>(
            modifier: modifier.value,
            position: inputs.animatedPosition(),
            size: inputs.animatedCGSize(),
            transform: inputs.transform
        ))
        outputs.preferences.makePreferenceWriter(inputs: inputs.preferences, key: Key.self, value: writer)
        return outputs
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _AnchorWritingModifier: Sendable {}

private struct MOSAnchorWriter<AnchorValue, Key>: Rule, AsyncAttribute where Key: PreferenceKey {
    @Attribute var modifier: _AnchorWritingModifier<AnchorValue, Key>
    @Attribute var position: ViewOrigin
    @Attribute var size: CGSize
    @Attribute var transform: ViewTransform

    var value: Key.Value {
        let geometry = AnchorGeometry(position: $position, size: $size, transform: $transform)
        let m = modifier
        return m.transform(m.anchor.prepare(geometry: geometry))
    }
}

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _AnchorTransformModifier<AnchorValue, Key>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Key: PreferenceKey {
    public var anchor: Anchor<AnchorValue>.Source
    public var transform: (inout Key.Value, Anchor<AnchorValue>) -> Void

    @inlinable
    nonisolated public init(anchor: Anchor<AnchorValue>.Source, transform: @escaping (inout Key.Value, Anchor<AnchorValue>) -> Void) {
        self.anchor = anchor
        self.transform = transform
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_AnchorTransformModifier<AnchorValue, Key>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        var outputs = body(_Graph(), inputs)
        guard inputs.preferences.contains(Key.self) else {
            return outputs
        }
        let transformer = Attribute(MOSAnchorTransformer<AnchorValue, Key>(
            modifier: modifier.value,
            position: inputs.animatedPosition(),
            size: inputs.animatedCGSize(),
            transform: inputs.transform
        ))
        outputs.preferences.makePreferenceTransformer(inputs: inputs.preferences, key: Key.self, transform: transformer)
        return outputs
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _AnchorTransformModifier: Sendable {}

private struct MOSAnchorTransformer<AnchorValue, Key>: Rule, AsyncAttribute where Key: PreferenceKey {
    @Attribute var modifier: _AnchorTransformModifier<AnchorValue, Key>
    @Attribute var position: ViewOrigin
    @Attribute var size: CGSize
    @Attribute var transform: ViewTransform

    var value: (inout Key.Value) -> Void {
        let geometry = AnchorGeometry(position: $position, size: $size, transform: $transform)
        let m = modifier
        let anchor = m.anchor.prepare(geometry: geometry)
        let body = m.transform
        return { body(&$0, anchor) }
    }
}

@available(OpenSwiftUI_v1_0, *)
extension View {
    /// Escreve na chave `K` um valor derivado da âncora `value` desta view (um retângulo ou um ponto que outra view
    /// converte para as suas coordenadas com o `GeometryProxy`).
    @inlinable
    nonisolated public func anchorPreference<A, K>(
        key _: K.Type = K.self,
        value: Anchor<A>.Source,
        transform: @escaping (Anchor<A>) -> K.Value
    ) -> some View where K: PreferenceKey {
        modifier(_AnchorWritingModifier<A, K>(anchor: value, transform: transform))
    }

    /// Altera o valor que já está na chave `K` usando a âncora `value` desta view.
    @inlinable
    nonisolated public func transformAnchorPreference<A, K>(
        key _: K.Type = K.self,
        value: Anchor<A>.Source,
        transform: @escaping (inout K.Value, Anchor<A>) -> Void
    ) -> some View where K: PreferenceKey {
        modifier(_AnchorTransformModifier<A, K>(anchor: value, transform: transform))
    }
}

// MARK: - Valor atrasado de uma preferência

/// O valor de uma preferência, lido depois que as views de dentro já o escreveram.
@available(OpenSwiftUI_v1_0, *)
public struct _PreferenceValue<Key> where Key: PreferenceKey {
    package var _mosAttribute: Attribute<Key.Value>

    package init(_mosAttribute: Attribute<Key.Value>) {
        self._mosAttribute = _mosAttribute
    }

    /// O valor atual. Lido dentro de uma regra do grafo, a regra passa a depender dele.
    public var wrappedValue: Key.Value {
        _mosAttribute.value
    }

    /// Uma view que mostra o conteúdo calculado a partir do valor da preferência.
    public func _force<T>(_ transform: @escaping (Key.Value) -> T) -> _PreferenceReadingView<Key, T> where T: View {
        _PreferenceReadingView(value: self, transform: transform)
    }
}

@available(*, unavailable)
extension _PreferenceValue: Sendable {}

@available(OpenSwiftUI_v1_0, *)
extension PreferenceKey {
    @inlinable
    public static func _delay<T>(_ transform: @escaping (_PreferenceValue<Self>) -> T) -> some View where T: View {
        _DelayedPreferenceView(transform: transform)
    }
}

/// Atributo indireto que começa no valor padrão da chave e depois segue a saída da chave do conteúdo.
private struct MOSDelayedPreference<Key: PreferenceKey> {
    let indirect: IndirectAttribute<Key.Value>

    init() {
        let source = GraphHost.currentHost.intern(Key.defaultValue, id: .preferenceKeyDefault)
        indirect = IndirectAttribute(source: source)
    }

    var attribute: Attribute<Key.Value> { indirect.attribute }

    /// Monta o conteúdo pedindo a chave e liga o indireto à saída dela. Se quem está fora não pediu a chave, ela sai
    /// das saídas de novo.
    func build(inputs: _ViewInputs, _ body: (_ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        var childInputs = inputs
        childInputs.preferences.add(Key.self)
        var outputs = body(childInputs)
        if let value = outputs.preferences[Key.self] {
            indirect.source = value
        }
        if !inputs.preferences.contains(Key.self) {
            outputs.preferences[Key.self] = nil
        }
        return outputs
    }
}

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _DelayedPreferenceView<Key, Content>: View, PrimitiveView, UnaryView where Key: PreferenceKey, Content: View {
    public var transform: (_PreferenceValue<Key>) -> Content

    @inlinable
    nonisolated public init(transform: @escaping (_PreferenceValue<Key>) -> Content) {
        self.transform = transform
    }

    nonisolated public init(key: Key.Type, transform: @escaping (_PreferenceValue<Key>) -> Content) {
        self.transform = transform
    }

    nonisolated public static func _makeView(view: _GraphValue<_DelayedPreferenceView<Key, Content>>, inputs: _ViewInputs) -> _ViewOutputs {
        let delayed = MOSDelayedPreference<Key>()
        let child = Attribute(MOSDelayedPreferenceChild<Key, Content>(view: view.value, preference: delayed.attribute))
        return delayed.build(inputs: inputs) { childInputs in
            Content.makeDebuggableView(view: _GraphValue(child), inputs: childInputs)
        }
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _DelayedPreferenceView: Sendable {}

private struct MOSDelayedPreferenceChild<Key, Content>: Rule, AsyncAttribute where Key: PreferenceKey, Content: View {
    @Attribute var view: _DelayedPreferenceView<Key, Content>
    let preference: Attribute<Key.Value>

    var value: Content {
        view.transform(_PreferenceValue(_mosAttribute: preference))
    }
}

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _PreferenceReadingView<Key, Content>: View, PrimitiveView, UnaryView where Key: PreferenceKey, Content: View {
    public var value: _PreferenceValue<Key>
    public var transform: (Key.Value) -> Content

    @inlinable
    nonisolated public init(value: _PreferenceValue<Key>, transform: @escaping (Key.Value) -> Content) {
        self.value = value
        self.transform = transform
    }

    nonisolated public static func _makeView(view: _GraphValue<_PreferenceReadingView<Key, Content>>, inputs: _ViewInputs) -> _ViewOutputs {
        let child = Attribute(MOSPreferenceReadingChild<Key, Content>(view: view.value))
        return Content.makeDebuggableView(view: _GraphValue(child), inputs: inputs)
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _PreferenceReadingView: Sendable {}

private struct MOSPreferenceReadingChild<Key, Content>: Rule, AsyncAttribute where Key: PreferenceKey, Content: View {
    @Attribute var view: _PreferenceReadingView<Key, Content>

    var value: Content {
        let v = view
        // a leitura do atributo da preferência dentro da regra registra a dependência
        return v.transform(v.value.wrappedValue)
    }
}

// MARK: - Overlay e fundo a partir de uma preferência

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _OverlayPreferenceModifier<Key, Overlay>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Key: PreferenceKey, Overlay: View {
    public var transform: (Key.Value) -> Overlay
    public var alignment: Alignment

    @inlinable
    nonisolated public init(alignment: Alignment, @ViewBuilder transform: @escaping (Key.Value) -> Overlay) {
        self.transform = transform
        self.alignment = alignment
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_OverlayPreferenceModifier<Key, Overlay>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        let delayed = MOSDelayedPreference<Key>()
        let layer = Attribute(MOSPreferenceLayer<Key, Overlay>(
            transform: modifier[offset: { .of(&$0.transform) }].value,
            preference: delayed.attribute
        ))
        return makeSecondaryLayerView(
            secondaryLayer: layer,
            alignment: modifier[offset: { .of(&$0.alignment) }].value,
            inputs: inputs,
            body: { graph, primaryInputs in delayed.build(inputs: primaryInputs) { body(graph, $0) } },
            flipOrder: false
        )
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _OverlayPreferenceModifier: Sendable {}

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _BackgroundPreferenceModifier<Key, Overlay>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Key: PreferenceKey, Overlay: View {
    public var transform: (Key.Value) -> Overlay
    public var alignment: Alignment

    @inlinable
    nonisolated public init(alignment: Alignment, @ViewBuilder transform: @escaping (Key.Value) -> Overlay) {
        self.transform = transform
        self.alignment = alignment
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_BackgroundPreferenceModifier<Key, Overlay>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        let delayed = MOSDelayedPreference<Key>()
        let layer = Attribute(MOSPreferenceLayer<Key, Overlay>(
            transform: modifier[offset: { .of(&$0.transform) }].value,
            preference: delayed.attribute
        ))
        return makeSecondaryLayerView(
            secondaryLayer: layer,
            alignment: modifier[offset: { .of(&$0.alignment) }].value,
            inputs: inputs,
            body: { graph, primaryInputs in delayed.build(inputs: primaryInputs) { body(graph, $0) } },
            flipOrder: true
        )
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _BackgroundPreferenceModifier: Sendable {}

private struct MOSPreferenceLayer<Key, Overlay>: Rule, AsyncAttribute where Key: PreferenceKey, Overlay: View {
    @Attribute var transform: (Key.Value) -> Overlay
    @Attribute var preference: Key.Value

    var value: Overlay {
        transform(preference)
    }
}

@available(OpenSwiftUI_v1_0, *)
extension View {
    /// Põe por cima da view o conteúdo calculado do valor que as views de dentro dela escreveram na chave.
    @inlinable
    nonisolated public func overlayPreferenceValue<K, V>(
        _ key: K.Type,
        alignment: Alignment = .center,
        @ViewBuilder _ transform: @escaping (K.Value) -> V
    ) -> some View where K: PreferenceKey, V: View {
        modifier(_OverlayPreferenceModifier<K, V>(alignment: alignment, transform: transform))
    }

    /// Põe atrás da view o conteúdo calculado do valor que as views de dentro dela escreveram na chave.
    @inlinable
    nonisolated public func backgroundPreferenceValue<K, V>(
        _ key: K.Type,
        alignment: Alignment = .center,
        @ViewBuilder _ transform: @escaping (K.Value) -> V
    ) -> some View where K: PreferenceKey, V: View {
        modifier(_BackgroundPreferenceModifier<K, V>(alignment: alignment, transform: transform))
    }

    @inlinable
    @_disfavoredOverload
    nonisolated public func overlayPreferenceValue<Key, T>(
        _ key: Key.Type = Key.self,
        @ViewBuilder _ transform: @escaping (Key.Value) -> T
    ) -> some View where Key: PreferenceKey, T: View {
        Key._delay { self.overlay($0._force(transform)) }
    }

    @inlinable
    @_disfavoredOverload
    nonisolated public func backgroundPreferenceValue<Key, T>(
        _ key: Key.Type = Key.self,
        @ViewBuilder _ transform: @escaping (Key.Value) -> T
    ) -> some View where Key: PreferenceKey, T: View {
        Key._delay { self.background($0._force(transform)) }
    }
}
