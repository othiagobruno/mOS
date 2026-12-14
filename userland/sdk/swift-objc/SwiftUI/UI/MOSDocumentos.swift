// Documentos: FileDocument e as configurações de leitura/gravação, e o fileExporter.
//
// O fileExporter abre o NSSavePanel do libSystem (userland/libsystem/appkit_extra.c). Hoje esse painel responde
// sempre Cancelar, então o exportador fecha e chama `onCancellation`, que é o que a Apple faz quando o usuário
// cancela. Quando o painel ganhar interface, a gravação abaixo (pelo FileWrapper do documento ou pelos dados do
// Transferable) já vale, sem mudança aqui.
public import Foundation
public import OpenSwiftUICore
public import UniformTypeIdentifiers
public import CoreTransferable
public import AppKit

// MARK: - FileDocument

/// Configuração de leitura de um documento: o tipo do conteúdo e o arquivo.
@available(macOS 11.0, *)
public struct FileDocumentReadConfiguration {
    public let contentType: UTType
    public let file: FileWrapper
    init(contentType: UTType, file: FileWrapper) { self.contentType = contentType; self.file = file }
}

/// Configuração de gravação de um documento: o tipo do conteúdo e o arquivo que já existe (nil num documento novo).
@available(macOS 11.0, *)
public struct FileDocumentWriteConfiguration {
    public let contentType: UTType
    public let existingFile: FileWrapper?
    init(contentType: UTType, existingFile: FileWrapper?) { self.contentType = contentType; self.existingFile = existingFile }
}

/// Um documento de valor que se lê e se grava como FileWrapper.
@available(macOS 11.0, *)
@preconcurrency public protocol FileDocument: Sendable {
    static var readableContentTypes: [UTType] { get }
    static var writableContentTypes: [UTType] { get }
    init(configuration: Self.ReadConfiguration) throws
    typealias ReadConfiguration = FileDocumentReadConfiguration
    func fileWrapper(configuration: Self.WriteConfiguration) throws -> FileWrapper
    typealias WriteConfiguration = FileDocumentWriteConfiguration
}

@available(macOS 11.0, *)
extension FileDocument {
    /// Como na Apple: por padrão grava nos mesmos tipos que lê.
    public static var writableContentTypes: [UTType] { readableContentTypes }
}

// MARK: - painel de salvar

/// Pergunta onde salvar. nil quando o usuário cancela (no mOS de hoje, sempre).
@MainActor
func _mosPerguntaOndeSalvar(nome: String?, tipo: UTType?) -> URL? {
    let painel = NSSavePanel.savePanel()
    painel.canCreateDirectories = true
    var n = nome ?? "Sem título"
    if let ext = tipo?.preferredFilenameExtension, (n as NSString).pathExtension.isEmpty { n += "." + ext }
    painel.nameFieldStringValue = n
    guard painel.runModal() == 1 /* NSModalResponseOK */ else { return nil }
    return painel.url
}

/// Mostra o painel quando `isPresented` vira verdadeiro e grava pelo `grava` (que recebe a URL escolhida).
private struct _MOSFileExporterModifier: ViewModifier {
    var isPresented: Binding<Bool>
    var nome: String?
    var tipo: UTType?
    var grava: (URL) throws -> Void
    var concluiu: (Result<URL, Error>) -> Void
    var cancelou: () -> Void

    func body(content: Content) -> some View {
        content.onChange(of: isPresented.wrappedValue) { presented in
            guard presented else { return }
            isPresented.wrappedValue = false
            guard let url = _mosPerguntaOndeSalvar(nome: nome, tipo: tipo) else { cancelou(); return }
            do { try grava(url); concluiu(.success(url)) } catch { concluiu(.failure(error)) }
        }
    }
}

private func _mosGravaDocumento<D: FileDocument>(_ doc: D, tipo: UTType, em url: URL) throws {
    let w = try doc.fileWrapper(configuration: FileDocumentWriteConfiguration(contentType: tipo, existingFile: nil))
    try w.write(to: url, options: .atomic, originalContentsURL: nil)
}

@available(macOS 11.0, *)
extension View {
    /// Exporta um documento para um arquivo que o usuário escolhe.
    public func fileExporter<D>(isPresented: Binding<Bool>, document: D?, contentType: UTType, defaultFilename: String? = nil,
                                onCompletion: @escaping (_ result: Result<URL, Error>) -> Void) -> some View where D: FileDocument {
        modifier(_MOSFileExporterModifier(isPresented: isPresented, nome: defaultFilename, tipo: contentType, grava: { url in
            if let d = document { try _mosGravaDocumento(d, tipo: contentType, em: url) }
        }, concluiu: onCompletion, cancelou: {}))
    }

    /// Exporta um documento, com os tipos aceitos e a ação de cancelar.
    @available(macOS 14.0, *)
    public func fileExporter<D>(isPresented: Binding<Bool>, document: D?, contentTypes: [UTType] = [], defaultFilename: String? = nil,
                                onCompletion: @escaping (Result<URL, Error>) -> Void,
                                onCancellation: @escaping () -> Void = {}) -> some View where D: FileDocument {
        let tipo = contentTypes.first ?? D.writableContentTypes.first ?? .data
        return modifier(_MOSFileExporterModifier(isPresented: isPresented, nome: defaultFilename, tipo: tipo, grava: { url in
            if let d = document { try _mosGravaDocumento(d, tipo: tipo, em: url) }
        }, concluiu: onCompletion, cancelou: onCancellation))
    }

    /// Exporta um item Transferable pelos dados da primeira representação exportável.
    @available(macOS 14.0, *)
    public func fileExporter<T>(isPresented: Binding<Bool>, item: T?, contentTypes: [UTType] = [], defaultFilename: String? = nil,
                                onCompletion: @escaping (Result<URL, Error>) -> Void,
                                onCancellation: @escaping () -> Void = {}) -> some View where T: Transferable {
        let tipo = contentTypes.first ?? T.exportedContentTypes().first
        return modifier(_MOSFileExporterModifier(isPresented: isPresented, nome: defaultFilename, tipo: tipo, grava: { url in
            guard let item else { return }
            let dados = _mosDadosParaArrastar(item)
            let escolhido = dados.first { d in tipo.map { UTType(d.0)?.conforms(to: $0) ?? false } ?? true } ?? dados.first
            guard let escolhido else { throw CocoaError(.fileWriteUnknown) }
            try escolhido.1.write(to: url, options: .atomic)
        }, concluiu: onCompletion, cancelou: onCancellation))
    }
}
