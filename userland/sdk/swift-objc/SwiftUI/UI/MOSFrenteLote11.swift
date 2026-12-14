// mOS — lote 11 do SwiftUI: View.accessibilityCustomContent e as mesmas variantes no ModifiedContent de
// AccessibilityAttachmentModifier, com as assinaturas do SDK (a importância é o AXCustomContentImportance do
// Accessibility, como na Apple). A entrada vai para o fim da customContentList das propriedades de acessibilidade do
// anexo, e um valor nil vira uma entrada que apaga a chave. A Apple troca a entrada que tem a mesma chave; aqui a chave
// é interna ao Core e a lista só cresce. O mOS não tem leitor de tela que
// leia essa lista: ela fica no nó de acessibilidade, como as outras propriedades.
public import Foundation
public import OpenSwiftUICore
@_spi(Private) import OpenSwiftUICore

/// Uma entrada da lista (nil apaga a chave).
private func _mosEntrada(_ key: AccessibilityCustomContentKey, _ value: Text?,
                         _ importance: AXCustomContent.Importance) -> AccessibilityCustomContentEntry {
    guard let value else { return AccessibilityCustomContentEntry(clearing: key) }
    return AccessibilityCustomContentEntry(key, value: value, importance: importance)
}

@available(macOS 12.0, *)
extension View {
    public func accessibilityCustomContent(_ key: AccessibilityCustomContentKey, _ value: Text?, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(key, value, importance)])
    }

    public func accessibilityCustomContent(_ key: AccessibilityCustomContentKey, _ valueKey: LocalizedStringKey, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(key, Text(valueKey), importance)])
    }

    @_disfavoredOverload public func accessibilityCustomContent(_ key: AccessibilityCustomContentKey, _ valueResource: LocalizedStringResource, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(key, Text(valueResource), importance)])
    }

    @_disfavoredOverload public func accessibilityCustomContent<V>(_ key: AccessibilityCustomContentKey, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> where V: StringProtocol {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(key, Text(value), importance)])
    }

    public func accessibilityCustomContent(_ label: Text, _ value: Text, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(label), value, importance)])
    }

    public func accessibilityCustomContent(_ labelKey: LocalizedStringKey, _ value: Text, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(labelKey), value, importance)])
    }

    @_disfavoredOverload public func accessibilityCustomContent(_ label: LocalizedStringResource, _ value: Text, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(Text(label)), value, importance)])
    }

    public func accessibilityCustomContent(_ labelKey: LocalizedStringKey, _ valueKey: LocalizedStringKey, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(labelKey), Text(valueKey), importance)])
    }

    @_disfavoredOverload public func accessibilityCustomContent(_ label: LocalizedStringResource, _ valueResource: LocalizedStringResource, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(Text(label)), Text(valueResource), importance)])
    }

    @_disfavoredOverload public func accessibilityCustomContent<V>(_ labelKey: LocalizedStringKey, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> where V: StringProtocol {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(labelKey), Text(value), importance)])
    }

    @_disfavoredOverload public func accessibilityCustomContent<V>(_ label: LocalizedStringResource, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> where V: StringProtocol {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(Text(label)), Text(value), importance)])
    }

    @_disfavoredOverload public func accessibilityCustomContent<L, V>(_ label: L, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Self, AccessibilityAttachmentModifier> where L: StringProtocol, V: StringProtocol {
        accessibility(AccessibilityProperties.CustomContentListKey.self, [_mosEntrada(AccessibilityCustomContentKey(Text(label)), Text(value), importance)])
    }
}

@available(macOS 12.0, *)
extension ModifiedContent where Modifier == AccessibilityAttachmentModifier {
    /// Acrescenta a entrada ao fim da lista do anexo.
    private func _mosAcrescentar(_ entrada: AccessibilityCustomContentEntry) -> ModifiedContent<Content, Modifier> {
        var lista = modifier.storage.value.properties[AccessibilityProperties.CustomContentListKey.self]
        lista.append(entrada)
        return update(AccessibilityProperties.CustomContentListKey.self, replacing: lista)
    }

    public func accessibilityCustomContent(_ key: AccessibilityCustomContentKey, _ value: Text?, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(key, value, importance))
    }

    public func accessibilityCustomContent(_ key: AccessibilityCustomContentKey, _ valueKey: LocalizedStringKey, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(key, Text(valueKey), importance))
    }

    @_disfavoredOverload public func accessibilityCustomContent(_ key: AccessibilityCustomContentKey, _ valueResource: LocalizedStringResource, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(key, Text(valueResource), importance))
    }

    @_disfavoredOverload public func accessibilityCustomContent<V>(_ key: AccessibilityCustomContentKey, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> where V: StringProtocol {
        _mosAcrescentar(_mosEntrada(key, Text(value), importance))
    }

    public func accessibilityCustomContent(_ label: Text, _ value: Text, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(label), value, importance))
    }

    public func accessibilityCustomContent(_ labelKey: LocalizedStringKey, _ value: Text, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(labelKey), value, importance))
    }

    @_disfavoredOverload public func accessibilityCustomContent(_ label: LocalizedStringResource, _ value: Text, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(Text(label)), value, importance))
    }

    public func accessibilityCustomContent(_ labelKey: LocalizedStringKey, _ valueKey: LocalizedStringKey, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(labelKey), Text(valueKey), importance))
    }

    @_disfavoredOverload public func accessibilityCustomContent(_ label: LocalizedStringResource, _ valueResource: LocalizedStringResource, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(Text(label)), Text(valueResource), importance))
    }

    @_disfavoredOverload public func accessibilityCustomContent<V>(_ labelKey: LocalizedStringKey, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> where V: StringProtocol {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(labelKey), Text(value), importance))
    }

    @_disfavoredOverload public func accessibilityCustomContent<V>(_ label: LocalizedStringResource, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> where V: StringProtocol {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(Text(label)), Text(value), importance))
    }

    @_disfavoredOverload public func accessibilityCustomContent<L, V>(_ label: L, _ value: V, importance: AXCustomContent.Importance = .default)
        -> ModifiedContent<Content, Modifier> where L: StringProtocol, V: StringProtocol {
        _mosAcrescentar(_mosEntrada(AccessibilityCustomContentKey(Text(label)), Text(value), importance))
    }
}
