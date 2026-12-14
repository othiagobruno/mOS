// mOS — lote 53 do SwiftUI: mais nomes que os apps do corpus importam (docs/swiftui-imports-faltam.tsv).
//  - DynamicTableRowContent.onInsert(of:perform:): o mesmo OnInsertTableRowModifier do dropDestination (MOSDragDrop):
//    o que cai sobre uma linha entra acima dela, ou abaixo na metade de baixo, um NSItemProvider por item solto;
//  - SharePreview(metadata:): a prévia pelos metadados de um link. O mOS não mostra folha de compartilhar, então a prévia
//    fica sem título;
//  - ShareLink(items:subject:message:preview:onPresentationChanged:): o mesmo botão que copia para a área de
//    transferência. Não há folha que se apresente, então a ação de apresentação não é chamada.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import Foundation
public import OpenSwiftUICore
public import UniformTypeIdentifiers
public import CoreTransferable
public import AppKit

@available(macOS 14.0, *)
extension DynamicTableRowContent {
    @MainActor @preconcurrency public func onInsert(of supportedContentTypes: [UTType],
                                                    perform action: @escaping (Int, [NSItemProvider]) -> Void)
        -> ModifiedContent<Self, OnInsertTableRowModifier> {
        ModifiedContent(content: self, modifier: OnInsertTableRowModifier(tipos: supportedContentTypes) { i, itens in
            let provedores = itens.map { item -> NSItemProvider in
                let p = NSItemProvider()
                for (t, d) in item.dados {
                    p.registerDataRepresentation(forTypeIdentifier: t, visibility: .all) { pronto in
                        pronto(d, nil)
                        return nil
                    }
                }
                return p
            }
            action(i, provedores)
        })
    }
}

@available(macOS 13.0, *)
extension SharePreview where Image == Never, Icon == Never {
    public init(metadata: Any) { self.init(titulo: Text(verbatim: ""), imagem: nil, icone: nil) }
}

@available(macOS 13.0, *)
extension ShareLink where Label == DefaultShareLinkLabel {
    public init(items: Data, subject: Text? = nil, message: Text? = nil,
                preview: @escaping (Data.Element) -> SharePreview<PreviewImage, PreviewIcon>,
                onPresentationChanged: ((Bool) -> Void)?) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: preview, rotulo: DefaultShareLinkLabel(titulo: nil))
    }
}
#endif

// MARK: - lote 54: campos do OpenURLOptions que vêm do UIKit e do BackBoard (SwiftUI de iOSSupport)
#if !OPENSWIFTUI_SWIFTUI_RENDERER
extension OpenURLOptions {
    /// As opções da cena do UIKit. O mOS não abre URLs por uma cena do UIKit: são opções vazias, da classe do UIKit
    /// do mOS (o processo precisa ter carregado o UIKit, como no iOSSupport).
    public var uiSceneOpenURLOptions: UISceneOpenURLOptions { UISceneOpenURLOptions() }
    /// O processo que pediu a abertura. O mOS não o conhece.
    public var originatingProcess: BSProcessHandle? { nil }
}
#endif
