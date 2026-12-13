// mOS — accessibilityHidden(_:) e accessibilityElement(children:) do SwiftUI.framework, com as assinaturas da
// Apple, sobre o AccessibilityAttachmentModifier do upstream: o primeiro anexa a visibilidade `.hidden` às
// propriedades do elemento (o mesmo que o accessibility(hidden:) antigo de MOSLote1.swift), o segundo cria o
// elemento novo com o comportamento dos filhos (ignore/contain/combine), que é o `behavior` do modificador.
public import Foundation
public import OpenSwiftUICore

@available(macOS 10.15, *)
extension View {
    /// Esconde (ou mostra) a view e os filhos dela das tecnologias assistivas.
    @available(macOS 11.0, *)
    public func accessibilityHidden(_ hidden: Bool) -> ModifiedContent<Self, AccessibilityAttachmentModifier> {
        accessibility(AccessibilityProperties.VisibilityKey.self, AccessibilityVisibilityStorage(adding: .hidden), isEnabled: hidden)
    }

    /// Cria um elemento de acessibilidade novo para esta view; `children` diz o que acontece com os elementos
    /// dos filhos (escondidos, contidos no novo ou combinados nele).
    public func accessibilityElement(children: AccessibilityChildBehavior = .ignore) -> some View {
        modifier(AccessibilityAttachmentModifier(storage: MutableBox(AccessibilityAttachment()), behavior: children))
    }
}
