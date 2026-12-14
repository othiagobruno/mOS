// mOS — lote 10 do SwiftUI no módulo OpenSwiftUI (os membros com contexto de extensão, como na Apple):
//  - List(_:editActions:rowContent:) e List(_:id:editActions:rowContent:) sem seleção: cada elemento da coleção vira
//    uma linha com um Binding para ele (EditableCollectionContent). Apagar e mover pela lista ainda não existem no
//    List do mOS; as linhas se editam pelo Binding.
//  - Image: Transferable, exportando PNG pelo ImageRenderer do mOS.
//  - NSWindow.beginSheet(content:completionHandler:) e endSheet(_:): a view vai numa janela com um
//    NSHostingController, apresentada como folha da janela pelo beginSheet do AppKit do mOS.
public import AppKit
public import CoreTransferable
public import Foundation
public import OpenSwiftUICore
public import UniformTypeIdentifiers
import MOSBridge

// MARK: - List com ações de edição

@available(macOS 13.0, *)
extension List where SelectionValue == Never {
    public init<Data, RowContent>(
        _ data: Binding<Data>,
        editActions: EditActions<Data>,
        @ViewBuilder rowContent: @escaping (Binding<Data.Element>) -> RowContent
    ) where Content == ForEach<IndexedIdentifierCollection<Data, Data.Element.ID>, Data.Element.ID,
                                EditableCollectionContent<RowContent, Data>>,
            Data: MutableCollection, Data: RandomAccessCollection, RowContent: View, Data.Element: Identifiable,
            Data.Index: Hashable {
        self.init(data, id: \Data.Element.id, editActions: editActions, rowContent: rowContent)
    }

    public init<Data, ID, RowContent>(
        _ data: Binding<Data>,
        id: KeyPath<Data.Element, ID>,
        editActions: EditActions<Data>,
        @ViewBuilder rowContent: @escaping (Binding<Data.Element>) -> RowContent
    ) where Content == ForEach<IndexedIdentifierCollection<Data, ID>, ID, EditableCollectionContent<RowContent, Data>>,
            Data: MutableCollection, Data: RandomAccessCollection, ID: Hashable, RowContent: View,
            Data.Index: Hashable {
        let colecao = IndexedIdentifierCollection(_base: data.wrappedValue, id: id)
        self.init {
            ForEach(colecao, id: \.self._id) { elemento in
                let indice = elemento._indice
                let ligacao = Binding<Data.Element>(
                    get: { data.wrappedValue[indice] },
                    set: { data.wrappedValue[indice] = $0 }
                )
                EditableCollectionContent<RowContent, Data>(_linhas: [AnyView(rowContent(ligacao))])
            }
        }
    }
}

// MARK: - Image: Transferable

@available(macOS 13.0, *)
extension Image: Transferable {
    public static var transferRepresentation: some TransferRepresentation {
        DataRepresentation(exportedContentType: .png) { imagem in
            _mosPNG(de: imagem) ?? Data()
        }
    }
}

/// O PNG de uma Image, desenhada pelo ImageRenderer no tamanho dela e codificada pelo NSBitmapImageRep do AppKit do
/// mOS (representationUsingType:properties:, tipo PNG = 4).
private func _mosPNG(de imagem: Image) -> Data? {
    guard let cg = ImageRenderer(content: imagem).cgImage,
          let alocado = mos_send(mos_class("NSBitmapImageRep"), "alloc"),
          let rep = mos_send_p(alocado, "initWithCGImage:", Unmanaged.passUnretained(cg).toOpaque())
    else { return nil }
    defer { mos_release(rep) }
    guard let dados = mos_send_pp(rep, "representationUsingType:properties:", UnsafeMutableRawPointer(bitPattern: 4), nil)
    else { return nil }
    return Unmanaged<NSData>.fromOpaque(dados).takeUnretainedValue() as Data
}

// MARK: - folha de janela com conteúdo SwiftUI

@available(macOS 13.0, *)
extension NSWindow {
    /// A folha que beginSheet(content:) apresentou: a janela e o controlador que hospeda a view.
    public class HostingSheetRepresentation<Content> where Content: View {
        let controlador: NSHostingController<Content>
        let janela: UnsafeMutableRawPointer?

        init(rootView: Content) {
            controlador = NSHostingController(rootView: rootView)
            janela = mos_send_p(mos_class("NSWindow"), "windowWithContentViewController:",
                                Unmanaged.passUnretained(controlador).toOpaque())
            if let janela { mos_retain(janela) }
        }

        deinit {
            if let janela { mos_release(janela) }
        }

        public var rootView: Content {
            get { controlador.rootView }
            set { controlador.rootView = newValue }
        }
    }

    /// Apresenta a view como folha desta janela (-[NSWindow beginSheet:completionHandler:] do AppKit do mOS).
    @discardableResult
    @MainActor
    public func beginSheet<V>(@ViewBuilder content: () -> V,
                              completionHandler: (() -> Void)? = nil) -> NSWindow.HostingSheetRepresentation<V>
        where V: View {
        let folha = HostingSheetRepresentation(rootView: content())
        let eu = Unmanaged.passUnretained(self).toOpaque()
        if let janela = folha.janela {
            // sem Optional.map para o bloco: o swift-frontend 6.4.2 caiu (SIGSEGV) no thunk de reabstração dele
            var bloco: UnsafeMutableRawPointer? = nil
            if let f = completionHandler {
                let fim: @convention(block) (Int) -> Void = { _ in f() }
                bloco = unsafeBitCast(fim as AnyObject, to: UnsafeMutableRawPointer.self)
            }
            _ = mos_send_pp(eu, "beginSheet:completionHandler:", janela, bloco)
        }
        return folha
    }

    /// Fecha a folha que beginSheet(content:) apresentou.
    @MainActor
    public func endSheet<V>(_ host: NSWindow.HostingSheetRepresentation<V>) where V: View {
        if let janela = host.janela {
            _ = mos_send_p(Unmanaged.passUnretained(self).toOpaque(), "endSheet:", janela)
        }
    }
}
