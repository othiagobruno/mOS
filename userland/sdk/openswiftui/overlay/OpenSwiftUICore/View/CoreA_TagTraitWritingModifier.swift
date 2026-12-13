//
//  CoreA_TagTraitWritingModifier.swift
//  OpenSwiftUICore
//
//  mOS: o `_TagTraitWritingModifier` do SwiftUICore (macOS 26), que o OpenSwiftUI (808ef19d) não tem. Desde o SDK 26 o
//  `View.tag(_:includeOptional:)` é emitido no app (@export(implementation)) e monta este modificador em vez de dois
//  `_trait(TagValueTraitKey...)`; por isso o app importa o acessor de metadados e a conformidade a ViewModifier.
//  Assinatura do SwiftUICore.swiftinterface do SDK; o corpo é do mOS e grava os mesmos dois traços que o caminho
//  antigo (TagValueTraitKey<V> e TagValueTraitKey<V?>), então Picker, TabView, List(selection:) e afins leem a tag
//  como antes.

package import OpenAttributeGraphShims

// MARK: - _TagTraitWritingModifier

/// Grava a tag de uma view (e, se pedido, a mesma tag como `Optional`) nos traços da lista de views.
@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _TagTraitWritingModifier<TagValue> where TagValue: Hashable {
    public let tag: TagValue

    public let includeOptional: Bool

    @inlinable
    nonisolated public init(tag: TagValue, includeOptional: Bool) {
        self.tag = tag
        self.includeOptional = includeOptional
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_TagTraitWritingModifier<TagValue>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        // traços só existem na lista de views; como view única, o conteúdo passa direto
        body(_Graph(), inputs)
    }

    nonisolated public static func _makeViewList(
        modifier: _GraphValue<_TagTraitWritingModifier<TagValue>>,
        inputs: _ViewListInputs,
        body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs
    ) -> _ViewListOutputs {
        var inputs = inputs
        let traits = Attribute(_MOSAddTagTraits(modifier: modifier.value, traits: OptionalAttribute(inputs.traits)))
        inputs.addTraitKey(TagValueTraitKey<TagValue>.self)
        inputs.addTraitKey(TagValueTraitKey<TagValue?>.self)
        inputs.traits = traits
        return body(_Graph(), inputs)
    }

    nonisolated public static func _viewListCount(
        inputs: _ViewListCountInputs,
        body: (_ViewListCountInputs) -> Int?
    ) -> Int? {
        body(inputs)
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _TagTraitWritingModifier: Sendable {}

@available(OpenSwiftUI_v1_0, *)
extension _TagTraitWritingModifier: ViewModifier, PrimitiveViewModifier {}

// MARK: - traços

private struct _MOSAddTagTraits<TagValue>: Rule where TagValue: Hashable {
    @Attribute var modifier: _TagTraitWritingModifier<TagValue>
    @OptionalAttribute var traits: ViewTraitCollection?

    var value: ViewTraitCollection {
        var traits = traits ?? ViewTraitCollection()
        let m = modifier
        traits[TagValueTraitKey<TagValue>.self] = .tagged(m.tag)
        traits[TagValueTraitKey<TagValue?>.self] = m.includeOptional ? .tagged(Optional(m.tag)) : .untagged
        return traits
    }
}
