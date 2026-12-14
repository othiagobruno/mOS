// ABI da fatia 2 (módulo de UI): sobrecargas de acessibilidade em ModifiedContent<_, AccessibilityAttachmentModifier>
// que faltavam. Nomes e assinaturas do swiftinterface do MacOSX.sdk. As que têm armazenamento no mOS (rótulo, dica,
// valor, identificador, prioridade) delegam para ele; as que o mOS ainda não guarda devolvem a própria view.
public import Foundation

extension ModifiedContent where Modifier == AccessibilityAttachmentModifier {
    // MARK: rótulo, dica e valor com isEnabled

    public func accessibilityLabel(_ label: Text, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityLabel(label) : self
    }
    public func accessibilityLabel(_ labelKey: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityLabel(Text(labelKey)) : self
    }
    @_disfavoredOverload
    public func accessibilityLabel<S>(_ label: S, isEnabled: Bool) -> ModifiedContent<Content, Modifier> where S: StringProtocol {
        isEnabled ? accessibilityLabel(Text(label)) : self
    }

    public func accessibilityHint(_ hint: Text, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityHint(hint) : self
    }
    public func accessibilityHint(_ hintKey: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityHint(Text(hintKey)) : self
    }
    @_disfavoredOverload
    public func accessibilityHint<S>(_ hint: S, isEnabled: Bool) -> ModifiedContent<Content, Modifier> where S: StringProtocol {
        isEnabled ? accessibilityHint(Text(hint)) : self
    }

    public func accessibilityValue(_ valueDescription: Text, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityValue(valueDescription) : self
    }
    public func accessibilityValue(_ valueKey: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityValue(Text(valueKey)) : self
    }
    @_disfavoredOverload
    public func accessibilityValue<S>(_ value: S, isEnabled: Bool) -> ModifiedContent<Content, Modifier> where S: StringProtocol {
        isEnabled ? accessibilityValue(Text(value)) : self
    }

    public func accessibilityIdentifier(_ identifier: String, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityIdentifier(identifier) : self
    }

    public func accessibilityHidden(_ hidden: Bool, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityHidden(hidden) : self
    }

    public func accessibilityRespondsToUserInteraction(_ respondsToUserInteraction: Bool, isEnabled: Bool) -> ModifiedContent<Content, Modifier> {
        isEnabled ? accessibilityRespondsToUserInteraction(respondsToUserInteraction) : self
    }

    // MARK: rótulos de entrada (comando de voz): o mOS não tem controle por voz

    public func accessibilityInputLabels(_ inputLabels: [Text]) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityInputLabels(_ inputLabels: [Text], isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityInputLabels(_ inputLabelKeys: [LocalizedStringKey]) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityInputLabels(_ inputLabelKeys: [LocalizedStringKey], isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }
    @_disfavoredOverload
    public func accessibilityInputLabels<S>(_ inputLabels: [S], isEnabled: Bool) -> ModifiedContent<Content, Modifier> where S: StringProtocol { self }

    // MARK: formas antigas com rótulo de argumento

    @available(macOS, deprecated: 100000.0, renamed: "accessibilityIdentifier(_:)")
    public func accessibility(identifier: String) -> ModifiedContent<Content, Modifier> { accessibilityIdentifier(identifier) }
    @available(macOS, deprecated: 100000.0, renamed: "accessibilityInputLabels(_:)")
    public func accessibility(inputLabels: [Text]) -> ModifiedContent<Content, Modifier> { accessibilityInputLabels(inputLabels) }
    @available(macOS, deprecated: 100000.0, renamed: "accessibilitySortPriority(_:)")
    public func accessibility(sortPriority: Double) -> ModifiedContent<Content, Modifier> { accessibilitySortPriority(sortPriority) }
    @available(macOS, deprecated: 100000.0, renamed: "accessibilityActivationPoint(_:)")
    public func accessibility(activationPoint: CGPoint) -> ModifiedContent<Content, Modifier> { accessibilityActivationPoint(activationPoint) }
    @available(macOS, deprecated: 100000.0, renamed: "accessibilityActivationPoint(_:)")
    public func accessibility(activationPoint: UnitPoint) -> ModifiedContent<Content, Modifier> { accessibilityActivationPoint(activationPoint) }
    @available(macOS, deprecated: 100000.0)
    public func accessibility(selectionIdentifier: AnyHashable) -> ModifiedContent<Content, Modifier> { self }

    // MARK: ponto de ativação, de arrastar e de soltar (o mOS não tem leitor de tela que os use)

    public func accessibilityActivationPoint(_ activationPoint: CGPoint) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityActivationPoint(_ activationPoint: CGPoint, isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityActivationPoint(_ activationPoint: UnitPoint) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityActivationPoint(_ activationPoint: UnitPoint, isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }

    public func accessibilityDragPoint(_ point: UnitPoint, description: Text) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityDragPoint(_ point: UnitPoint, description: Text, isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityDragPoint(_ point: UnitPoint, description: LocalizedStringKey) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityDragPoint(_ point: UnitPoint, description: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }
    @_disfavoredOverload
    public func accessibilityDragPoint<S>(_ point: UnitPoint, description: S) -> ModifiedContent<Content, Modifier> where S: StringProtocol { self }
    @_disfavoredOverload
    public func accessibilityDragPoint<S>(_ point: UnitPoint, description: S, isEnabled: Bool) -> ModifiedContent<Content, Modifier> where S: StringProtocol { self }

    public func accessibilityDropPoint(_ point: UnitPoint, description: Text) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityDropPoint(_ point: UnitPoint, description: Text, isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityDropPoint(_ point: UnitPoint, description: LocalizedStringKey) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityDropPoint(_ point: UnitPoint, description: LocalizedStringKey, isEnabled: Bool) -> ModifiedContent<Content, Modifier> { self }
    @_disfavoredOverload
    public func accessibilityDropPoint<S>(_ point: UnitPoint, description: S) -> ModifiedContent<Content, Modifier> where S: StringProtocol { self }
    @_disfavoredOverload
    public func accessibilityDropPoint<S>(_ point: UnitPoint, description: S, isEnabled: Bool) -> ModifiedContent<Content, Modifier> where S: StringProtocol { self }

    // MARK: estado de rolagem e tipo de texto

    public func accessibilityScrollStatus(_ status: Text, isEnabled: Bool = true) -> ModifiedContent<Content, Modifier> { self }
    public func accessibilityScrollStatus(_ statusKey: LocalizedStringKey, isEnabled: Bool = true) -> ModifiedContent<Content, Modifier> { self }
    @_disfavoredOverload
    public func accessibilityScrollStatus(_ status: some StringProtocol, isEnabled: Bool = true) -> ModifiedContent<Content, Modifier> { self }

    public func accessibilityTextContentType(_ textContentType: AccessibilityTextContentType) -> ModifiedContent<Content, Modifier> { self }
}
