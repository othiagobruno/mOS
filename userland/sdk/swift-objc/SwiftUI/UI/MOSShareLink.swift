// mOS — ShareLink, SharePreview e DefaultShareLinkLabel (macOS 13+) com as assinaturas da Apple.
//
// O mOS não tem serviços de compartilhamento (NSSharingService) nem a folha de compartilhar do sistema. O ShareLink
// é um botão que exporta cada item pelas representações Transferable dele (CoreTransferable.framework do mOS) e põe
// o resultado na área de transferência geral (NSPasteboard): texto e URL vão como texto, os outros tipos pelos dados
// do primeiro tipo exportável. O assunto e a mensagem ficam guardados mas não vão para a área de transferência, e a
// prévia (SharePreview) não é mostrada: não há folha onde mostrá-la.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import AppKit
public import OpenSwiftUICore
public import Foundation
public import CoreTransferable
public import UniformTypeIdentifiers

// MARK: - SharePreview

@available(macOS 13.0, *)
public struct SharePreview<Image, Icon> where Image: Transferable, Icon: Transferable {
    let titulo: Text
    let imagem: Image?
    let icone: Icon?

    public init(_ titleKey: LocalizedStringKey, image: Image, icon: Icon) {
        self.init(Text(titleKey), image: image, icon: icon)
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image: Image, icon: Icon) where S: StringProtocol {
        self.init(Text(title), image: image, icon: icon)
    }
    public init(_ title: Text, image: Image, icon: Icon) {
        titulo = title; imagem = image; icone = icon
    }
    init(titulo: Text, imagem: Image?, icone: Icon?) {
        self.titulo = titulo; self.imagem = imagem; self.icone = icone
    }
}

@available(macOS 13.0, *)
extension SharePreview where Image == Never {
    public init(_ titleKey: LocalizedStringKey, icon: Icon) { self.init(titulo: Text(titleKey), imagem: nil, icone: icon) }
    @_disfavoredOverload
    public init<S>(_ title: S, icon: Icon) where S: StringProtocol { self.init(titulo: Text(title), imagem: nil, icone: icon) }
    public init(_ title: Text, icon: Icon) { self.init(titulo: title, imagem: nil, icone: icon) }
}

@available(macOS 13.0, *)
extension SharePreview where Icon == Never {
    public init(_ titleKey: LocalizedStringKey, image: Image) { self.init(titulo: Text(titleKey), imagem: image, icone: nil) }
    @_disfavoredOverload
    public init<S>(_ title: S, image: Image) where S: StringProtocol { self.init(titulo: Text(title), imagem: image, icone: nil) }
    public init(_ title: Text, image: Image) { self.init(titulo: title, imagem: image, icone: nil) }
}

@available(macOS 13.0, *)
extension SharePreview where Image == Never, Icon == Never {
    public init(_ titleKey: LocalizedStringKey) { self.init(titulo: Text(titleKey), imagem: nil, icone: nil) }
    @_disfavoredOverload
    public init<S>(_ title: S) where S: StringProtocol { self.init(titulo: Text(title), imagem: nil, icone: nil) }
    public init(_ title: Text) { self.init(titulo: title, imagem: nil, icone: nil) }
}

// MARK: - DefaultShareLinkLabel

/// O rótulo padrão: o título dado (ou "Compartilhar") com o ícone de compartilhar.
@available(macOS 13.0, *)
public struct DefaultShareLinkLabel: View {
    let titulo: Text?
    init(titulo: Text?) { self.titulo = titulo }

    public var body: some View {
        Label {
            titulo ?? Text("Compartilhar")
        } icon: {
            Image(systemName: "square.and.arrow.up")
        }
    }
}

// MARK: - ShareLink

@available(macOS 13.0, *)
public struct ShareLink<Data, PreviewImage, PreviewIcon, Label>: View
    where Data: RandomAccessCollection, PreviewImage: Transferable, PreviewIcon: Transferable, Label: View,
          Data.Element: Transferable {
    let itens: Data
    let assunto: Text?
    let mensagem: Text?
    let previa: ((Data.Element) -> SharePreview<PreviewImage, PreviewIcon>)?
    let rotulo: Label

    init(itens: Data, assunto: Text?, mensagem: Text?, previa: ((Data.Element) -> SharePreview<PreviewImage, PreviewIcon>)?,
         rotulo: Label) {
        self.itens = itens; self.assunto = assunto; self.mensagem = mensagem; self.previa = previa; self.rotulo = rotulo
    }

    public init(items: Data, subject: Text? = nil, message: Text? = nil,
                preview: @escaping (Data.Element) -> SharePreview<PreviewImage, PreviewIcon>, @ViewBuilder label: () -> Label) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: preview, rotulo: label())
    }

    public var body: some View {
        let itens = Array(self.itens)
        return Button {
            _mosCompartilhar(itens)
        } label: {
            rotulo
        }
        .disabled(itens.isEmpty)
    }
}

@available(macOS 13.0, *)
extension ShareLink {
    public init<I>(item: I, subject: Text? = nil, message: Text? = nil, preview: SharePreview<PreviewImage, PreviewIcon>,
                   @ViewBuilder label: () -> Label) where Data == CollectionOfOne<I>, I: Transferable {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: { _ in preview }, rotulo: label())
    }
}

@available(macOS 13.0, *)
extension ShareLink where PreviewImage == Never, PreviewIcon == Never, Data.Element == URL {
    public init(items: Data, subject: Text? = nil, message: Text? = nil, @ViewBuilder label: () -> Label) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: label())
    }
}

@available(macOS 13.0, *)
extension ShareLink where PreviewImage == Never, PreviewIcon == Never, Data.Element == String {
    public init(items: Data, subject: Text? = nil, message: Text? = nil, @ViewBuilder label: () -> Label) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: label())
    }
}

@available(macOS 13.0, *)
extension ShareLink where PreviewImage == Never, PreviewIcon == Never {
    public init(item: URL, subject: Text? = nil, message: Text? = nil, @ViewBuilder label: () -> Label)
        where Data == CollectionOfOne<URL> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil, rotulo: label())
    }
    public init(item: String, subject: Text? = nil, message: Text? = nil, @ViewBuilder label: () -> Label)
        where Data == CollectionOfOne<String> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil, rotulo: label())
    }
}

@available(macOS 13.0, *)
extension ShareLink where Label == DefaultShareLinkLabel {
    public init(items: Data, subject: Text? = nil, message: Text? = nil,
                preview: @escaping (Data.Element) -> SharePreview<PreviewImage, PreviewIcon>) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: preview, rotulo: DefaultShareLinkLabel(titulo: nil))
    }
    public init(_ titleKey: LocalizedStringKey, items: Data, subject: Text? = nil, message: Text? = nil,
                preview: @escaping (Data.Element) -> SharePreview<PreviewImage, PreviewIcon>) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: preview, rotulo: DefaultShareLinkLabel(titulo: Text(titleKey)))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, items: Data, subject: Text? = nil, message: Text? = nil,
                   preview: @escaping (Data.Element) -> SharePreview<PreviewImage, PreviewIcon>) where S: StringProtocol {
        self.init(itens: items, assunto: subject, mensagem: message, previa: preview, rotulo: DefaultShareLinkLabel(titulo: Text(title)))
    }
    public init(_ title: Text, items: Data, subject: Text? = nil, message: Text? = nil,
                preview: @escaping (Data.Element) -> SharePreview<PreviewImage, PreviewIcon>) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: preview, rotulo: DefaultShareLinkLabel(titulo: title))
    }

    public init<I>(item: I, subject: Text? = nil, message: Text? = nil, preview: SharePreview<PreviewImage, PreviewIcon>)
        where Data == CollectionOfOne<I>, I: Transferable {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: { _ in preview },
                  rotulo: DefaultShareLinkLabel(titulo: nil))
    }
    public init<I>(_ titleKey: LocalizedStringKey, item: I, subject: Text? = nil, message: Text? = nil,
                   preview: SharePreview<PreviewImage, PreviewIcon>) where Data == CollectionOfOne<I>, I: Transferable {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: { _ in preview },
                  rotulo: DefaultShareLinkLabel(titulo: Text(titleKey)))
    }
    @_disfavoredOverload
    public init<S, I>(_ title: S, item: I, subject: Text? = nil, message: Text? = nil,
                      preview: SharePreview<PreviewImage, PreviewIcon>)
        where Data == CollectionOfOne<I>, S: StringProtocol, I: Transferable {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: { _ in preview },
                  rotulo: DefaultShareLinkLabel(titulo: Text(title)))
    }
    public init<I>(_ title: Text, item: I, subject: Text? = nil, message: Text? = nil,
                   preview: SharePreview<PreviewImage, PreviewIcon>) where Data == CollectionOfOne<I>, I: Transferable {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: { _ in preview },
                  rotulo: DefaultShareLinkLabel(titulo: title))
    }
}

@available(macOS 13.0, *)
extension ShareLink where PreviewImage == Never, PreviewIcon == Never, Label == DefaultShareLinkLabel, Data.Element == URL {
    public init(items: Data, subject: Text? = nil, message: Text? = nil) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: nil))
    }
    public init(_ titleKey: LocalizedStringKey, items: Data, subject: Text? = nil, message: Text? = nil) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: Text(titleKey)))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, items: Data, subject: Text? = nil, message: Text? = nil) where S: StringProtocol {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: Text(title)))
    }
    public init(_ title: Text, items: Data, subject: Text? = nil, message: Text? = nil) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: title))
    }
}

@available(macOS 13.0, *)
extension ShareLink where PreviewImage == Never, PreviewIcon == Never, Label == DefaultShareLinkLabel, Data.Element == String {
    public init(items: Data, subject: Text? = nil, message: Text? = nil) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: nil))
    }
    public init(_ titleKey: LocalizedStringKey, items: Data, subject: Text? = nil, message: Text? = nil) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: Text(titleKey)))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, items: Data, subject: Text? = nil, message: Text? = nil) where S: StringProtocol {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: Text(title)))
    }
    public init(_ title: Text, items: Data, subject: Text? = nil, message: Text? = nil) {
        self.init(itens: items, assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: title))
    }
}

@available(macOS 13.0, *)
extension ShareLink where PreviewImage == Never, PreviewIcon == Never, Label == DefaultShareLinkLabel {
    public init(item: URL, subject: Text? = nil, message: Text? = nil) where Data == CollectionOfOne<URL> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: nil))
    }
    public init(item: String, subject: Text? = nil, message: Text? = nil) where Data == CollectionOfOne<String> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: nil))
    }
    public init(_ titleKey: LocalizedStringKey, item: URL, subject: Text? = nil, message: Text? = nil)
        where Data == CollectionOfOne<URL> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil,
                  rotulo: DefaultShareLinkLabel(titulo: Text(titleKey)))
    }
    public init(_ titleKey: LocalizedStringKey, item: String, subject: Text? = nil, message: Text? = nil)
        where Data == CollectionOfOne<String> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil,
                  rotulo: DefaultShareLinkLabel(titulo: Text(titleKey)))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, item: URL, subject: Text? = nil, message: Text? = nil)
        where Data == CollectionOfOne<URL>, S: StringProtocol {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil,
                  rotulo: DefaultShareLinkLabel(titulo: Text(title)))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, item: String, subject: Text? = nil, message: Text? = nil)
        where Data == CollectionOfOne<String>, S: StringProtocol {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil,
                  rotulo: DefaultShareLinkLabel(titulo: Text(title)))
    }
    public init(_ title: Text, item: URL, subject: Text? = nil, message: Text? = nil) where Data == CollectionOfOne<URL> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: title))
    }
    public init(_ title: Text, item: String, subject: Text? = nil, message: Text? = nil) where Data == CollectionOfOne<String> {
        self.init(itens: CollectionOfOne(item), assunto: subject, mensagem: message, previa: nil, rotulo: DefaultShareLinkLabel(titulo: title))
    }
}

// MARK: - a ação: itens na área de transferência

/// Um item pronto para a área de transferência: tipo (UTI) e dados, ou texto.
struct _MOSItemColado: Sendable {
    let tipo: String
    let dados: Foundation.Data?
    let texto: String?
}

/// Exporta cada item (texto e URL direto; o resto pelo primeiro tipo exportável) e escreve todos na área de
/// transferência geral, um NSPasteboardItem por item.
@available(macOS 13.0, *)
func _mosCompartilhar<T: Transferable>(_ itens: [T]) {
    nonisolated(unsafe) let lista = itens
    Task { @MainActor in
        var prontos: [_MOSItemColado] = []
        for item in lista {
            if let s = item as? String {
                prontos.append(_MOSItemColado(tipo: UTType.utf8PlainText.identifier, dados: nil, texto: s))
            } else if let u = item as? URL {
                prontos.append(_MOSItemColado(tipo: u.isFileURL ? UTType.fileURL.identifier : UTType.url.identifier,
                                              dados: nil, texto: u.absoluteString))
            } else if let tipo = item.exportedContentTypes().first,
                      let d = try? await item.exported(as: tipo) {
                prontos.append(_MOSItemColado(tipo: tipo.identifier, dados: d, texto: nil))
            }
        }
        _mosEscreverNaAreaDeTransferencia(prontos)
    }
}

@MainActor
func _mosEscreverNaAreaDeTransferencia(_ prontos: [_MOSItemColado]) {
    guard !prontos.isEmpty else { return }
    let pb = NSPasteboard.general
    pb.clearContents()
    var objetos: [NSPasteboardItem] = []
    for p in prontos {
        let it = NSPasteboardItem()
        if let t = p.texto {
            _ = it.setString(t, forType: p.tipo)
            if p.tipo != UTType.utf8PlainText.identifier {
                _ = it.setString(t, forType: UTType.utf8PlainText.identifier)
            }
        } else if let d = p.dados {
            _ = it.setData(d, forType: p.tipo)
        }
        objetos.append(it)
    }
    _ = pb.write(objetos)
}
#endif
