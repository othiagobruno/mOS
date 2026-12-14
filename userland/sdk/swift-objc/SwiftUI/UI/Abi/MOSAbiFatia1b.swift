// mOS: modificadores de acessibilidade da fatia 1 da ABI do SwiftUI que devolvem
// ModifiedContent<Self, AccessibilityAttachmentModifier>. Assinaturas do swiftinterface do MacOSX.sdk; os corpos
// gravam a propriedade nas AccessibilityProperties do mOS (rótulo, dica, valor, identificador, prioridade, pontos de
// ativação), com `isEnabled` decidindo se ela vale. As que o mOS não guarda (zoom, status de rolagem, identificador
// de seleção) devolvem o modificador vazio.
public import Foundation
public import OpenSwiftUICore
public import CoreGraphics

@available(macOS 11.0, *)
extension View {
    private func _mosAcessibilidadeVazia() -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.HintsKey.self, [], isEnabled: false)
    }

    // MARK: rótulo, dica, valor e identificador com isEnabled

    nonisolated public func accessibilityLabel(_ label: Text, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.LabelKey.self, AccessibilityLabelStorage(texts: [label]), isEnabled: isEnabled)
    }
    nonisolated public func accessibilityLabel(_ labelKey: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityLabel(Text(labelKey), isEnabled: isEnabled)
    }
    @_disfavoredOverload
    nonisolated public func accessibilityLabel<S>(_ label: S, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        accessibilityLabel(Text(label), isEnabled: isEnabled)
    }

    nonisolated public func accessibilityHint(_ hint: Text, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.HintsKey.self, [hint], isEnabled: isEnabled)
    }
    nonisolated public func accessibilityHint(_ hintKey: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityHint(Text(hintKey), isEnabled: isEnabled)
    }
    @_disfavoredOverload
    nonisolated public func accessibilityHint<S>(_ hint: S, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        accessibilityHint(Text(hint), isEnabled: isEnabled)
    }

    nonisolated public func accessibilityValue(_ valueDescription: Text, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.ValueKey.self, AccessibilityValueStorage(description: valueDescription), isEnabled: isEnabled)
    }
    nonisolated public func accessibilityValue(_ valueKey: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityValue(Text(valueKey), isEnabled: isEnabled)
    }
    @_disfavoredOverload
    nonisolated public func accessibilityValue<S>(_ value: S, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        accessibilityValue(Text(value), isEnabled: isEnabled)
    }

    nonisolated public func accessibilityIdentifier(_ identifier: String, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.IdentifierKey.self, AccessibilityIdentifierStorage(identifier), isEnabled: isEnabled)
    }

    nonisolated public func accessibilityHidden(_ hidden: Bool, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.VisibilityKey.self, AccessibilityVisibilityStorage(adding: .hidden), isEnabled: hidden && isEnabled)
    }

    nonisolated public func accessibilityRespondsToUserInteraction(_ respondsToUserInteraction: Bool, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosAcessibilidadeVazia()
    }

    @available(macOS 12.0, *)
    nonisolated public func accessibilityTextContentType(_ value: AccessibilityTextContentType) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.TextContentTypeKey.self, value)
    }

    // MARK: rótulos de entrada (comando de voz)

    nonisolated public func accessibilityInputLabels(_ inputLabels: [Text]) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.InputLabelsKey.self, inputLabels)
    }
    nonisolated public func accessibilityInputLabels(_ inputLabels: [Text], isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.InputLabelsKey.self, inputLabels, isEnabled: isEnabled)
    }
    nonisolated public func accessibilityInputLabels(_ inputLabelKeys: [LocalizedStringKey]) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityInputLabels(inputLabelKeys.map { Text($0) })
    }
    nonisolated public func accessibilityInputLabels(_ inputLabelKeys: [LocalizedStringKey], isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityInputLabels(inputLabelKeys.map { Text($0) }, isEnabled: isEnabled)
    }
    @_disfavoredOverload
    nonisolated public func accessibilityInputLabels<S>(_ inputLabels: [S], isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        accessibilityInputLabels(inputLabels.map { Text($0) }, isEnabled: isEnabled)
    }

    // MARK: pontos de ativação, de arrasto e de soltura

    private func _mosPonto(_ tipo: AccessibilityActivationKind.RawValue, _ local: AccessibilityActivationPoint.Location,
                           _ ligado: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.ActivationPointKey.self, AccessibilityActivationPointStorage(kind: tipo, point: local), isEnabled: ligado)
    }

    nonisolated public func accessibilityActivationPoint(_ activationPoint: CGPoint) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.activate, .point(activationPoint), true)
    }
    nonisolated public func accessibilityActivationPoint(_ activationPoint: UnitPoint) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.activate, .unitPoint(activationPoint), true)
    }
    @available(macOS 14.0, *)
    nonisolated public func accessibilityActivationPoint(_ activationPoint: CGPoint, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.activate, .point(activationPoint), isEnabled)
    }
    @available(macOS 14.0, *)
    nonisolated public func accessibilityActivationPoint(_ activationPoint: UnitPoint, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.activate, .unitPoint(activationPoint), isEnabled)
    }

    @available(macOS 15.0, *)
    nonisolated public func accessibilityDragPoint(_ point: UnitPoint, description: Text) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drag(description), .unitPoint(point), true)
    }
    @available(macOS 15.0, *)
    nonisolated public func accessibilityDragPoint(_ point: UnitPoint, description: LocalizedStringKey) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drag(Text(description)), .unitPoint(point), true)
    }
    @available(macOS 15.0, *)
    @_disfavoredOverload
    nonisolated public func accessibilityDragPoint<S>(_ point: UnitPoint, description: S) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        _mosPonto(.drag(Text(description)), .unitPoint(point), true)
    }
    @available(macOS 15.0, *)
    nonisolated public func accessibilityDragPoint(_ point: UnitPoint, description: Text, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drag(description), .unitPoint(point), isEnabled)
    }
    @available(macOS 15.0, *)
    nonisolated public func accessibilityDragPoint(_ point: UnitPoint, description: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drag(Text(description)), .unitPoint(point), isEnabled)
    }
    @available(macOS 15.0, *)
    @_disfavoredOverload
    nonisolated public func accessibilityDragPoint<S>(_ point: UnitPoint, description: S, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        _mosPonto(.drag(Text(description)), .unitPoint(point), isEnabled)
    }

    @available(macOS 15.0, *)
    nonisolated public func accessibilityDropPoint(_ point: UnitPoint, description: Text) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drop(description), .unitPoint(point), true)
    }
    @available(macOS 15.0, *)
    nonisolated public func accessibilityDropPoint(_ point: UnitPoint, description: LocalizedStringKey) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drop(Text(description)), .unitPoint(point), true)
    }
    @available(macOS 15.0, *)
    @_disfavoredOverload
    nonisolated public func accessibilityDropPoint<S>(_ point: UnitPoint, description: S) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        _mosPonto(.drop(Text(description)), .unitPoint(point), true)
    }
    @available(macOS 15.0, *)
    nonisolated public func accessibilityDropPoint(_ point: UnitPoint, description: Text, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drop(description), .unitPoint(point), isEnabled)
    }
    @available(macOS 15.0, *)
    nonisolated public func accessibilityDropPoint(_ point: UnitPoint, description: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosPonto(.drop(Text(description)), .unitPoint(point), isEnabled)
    }
    @available(macOS 15.0, *)
    @_disfavoredOverload
    nonisolated public func accessibilityDropPoint<S>(_ point: UnitPoint, description: S, isEnabled: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> where S: StringProtocol {
        _mosPonto(.drop(Text(description)), .unitPoint(point), isEnabled)
    }

    // MARK: status de rolagem (o mOS não tem leitor de tela que o anuncie)

    @available(macOS 15.0, *)
    nonisolated public func accessibilityScrollStatus(_ status: Text, isEnabled: Bool = true) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosAcessibilidadeVazia()
    }
    @available(macOS 15.0, *)
    nonisolated public func accessibilityScrollStatus(_ statusKey: LocalizedStringKey, isEnabled: Bool = true) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosAcessibilidadeVazia()
    }
    @available(macOS 15.0, *)
    @_disfavoredOverload
    nonisolated public func accessibilityScrollStatus(_ status: some StringProtocol, isEnabled: Bool = true) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosAcessibilidadeVazia()
    }

}

// MARK: - API antiga (macOS 10.15)

@available(macOS 10.15, *)
extension View {

    @available(macOS, introduced: 10.15, deprecated: 100000.0, renamed: "accessibilityInputLabels(_:)")
    nonisolated public func accessibility(inputLabels: [Text]) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityInputLabels(inputLabels)
    }
    @available(macOS, introduced: 10.15, deprecated: 100000.0, renamed: "accessibilitySortPriority(_:)")
    nonisolated public func accessibility(sortPriority: Double) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.SortPriorityKey.self, sortPriority)
    }
    @available(macOS, introduced: 10.15, deprecated: 100000.0, renamed: "accessibilityActivationPoint(_:)")
    nonisolated public func accessibility(activationPoint: CGPoint) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityActivationPoint(activationPoint)
    }
    @available(macOS, introduced: 10.15, deprecated: 100000.0, renamed: "accessibilityActivationPoint(_:)")
    nonisolated public func accessibility(activationPoint: UnitPoint) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibilityActivationPoint(activationPoint)
    }
    @available(macOS, deprecated, introduced: 10.15)
    nonisolated public func accessibility(selectionIdentifier: AnyHashable) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        _mosAcessibilidadeVazia()
    }
}
