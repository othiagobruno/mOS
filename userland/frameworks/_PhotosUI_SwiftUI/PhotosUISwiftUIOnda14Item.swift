// mOS — _PhotosUI_SwiftUI: o item escolhido no seletor (PhotosPickerItem), a política de codificação, o comportamento
// da seleção, o estilo do seletor e o Transferable do PHLivePhoto.
//
// No Photos do mOS (userland/frameworks/Photos) o identificador local de um asset é o caminho do arquivo na biblioteca
// (~/Imagens): o item guarda esse caminho e carrega o Transferable direto do arquivo, pelo tipo da extensão.
public import Foundation
public import OpenSwiftUI
public import UniformTypeIdentifiers
public import CoreTransferable
public import PhotosUI

// MARK: - erros do Photos (PHError.h)

internal enum _MOSErroFotos {
    static let dominio = "PHPhotosErrorDomain"
    static let identificadorNaoEncontrado = 3201   // PHPhotosErrorIdentifierNotFound
    static let recursoFaltando = 3303              // PHPhotosErrorMissingResource
    static let mudancaNaoSuportada = 3300          // PHPhotosErrorChangeNotSupported
    static let acessoRestrito = 3310               // PHPhotosErrorAccessRestricted
    static let acessoNegado = 3311                 // PHPhotosErrorAccessUserDenied

    static func erro(_ codigo: Int, _ texto: String) -> NSError {
        NSError(domain: dominio._bridgeToObjectiveC(), code: codigo,
                userInfo: [NSLocalizedDescriptionKey: texto._bridgeToObjectiveC()]._bridgeToObjectiveC())
    }
}

// MARK: - comportamento da seleção, estilo e política de codificação

@available(iOS 17.0, macOS 14.0, *)
public struct PhotosPickerSelectionBehavior: Equatable, Hashable, Sendable {
    internal let _valor: Int

    /// a seleção vale quando o usuário confirma (Adicionar)
    public static let `default` = PhotosPickerSelectionBehavior(_valor: 0)
    /// como o padrão, com a ordem da escolha numerada
    public static let ordered = PhotosPickerSelectionBehavior(_valor: 1)
    /// a seleção é entregue a cada toque, sem confirmar
    public static let continuous = PhotosPickerSelectionBehavior(_valor: 2)
    public static let continuousAndOrdered = PhotosPickerSelectionBehavior(_valor: 3)

    internal var _continua: Bool { _valor >= 2 }
    internal var _ordenada: Bool { _valor & 1 == 1 }

    public static func == (a: PhotosPickerSelectionBehavior, b: PhotosPickerSelectionBehavior) -> Bool { a._valor == b._valor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_valor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 17.0, macOS 14.0, *)
public struct PhotosPickerStyle: Equatable, Hashable, Sendable {
    internal let _valor: Int

    /// um botão que abre o seletor numa folha
    public static let presentation = PhotosPickerStyle(_valor: 0)
    /// o seletor no lugar da view, com a grade inteira
    public static let inline = PhotosPickerStyle(_valor: 1)
    /// o seletor no lugar da view, numa faixa de uma linha
    public static let compact = PhotosPickerStyle(_valor: 2)

    public static func == (a: PhotosPickerStyle, b: PhotosPickerStyle) -> Bool { a._valor == b._valor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_valor) }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

@available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
public struct PhotosPickerItem: Equatable, Hashable, @unchecked Sendable {
    @available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
    public struct EncodingDisambiguationPolicy: Equatable, Hashable, Sendable {
        internal let _valor: Int

        /// o sistema escolhe (no mOS, o arquivo como está na biblioteca)
        public static let automatic = EncodingDisambiguationPolicy(_valor: 0)
        /// o formato atual do arquivo, sem conversão
        public static let current = EncodingDisambiguationPolicy(_valor: 1)
        /// o formato mais compatível; o mOS não converte (HEIC continua HEIC): o tipo oferecido é o do arquivo
        public static let compatible = EncodingDisambiguationPolicy(_valor: 2)

        public static func == (a: EncodingDisambiguationPolicy, b: EncodingDisambiguationPolicy) -> Bool { a._valor == b._valor }
        public func hash(into hasher: inout Hasher) { hasher.combine(_valor) }
        public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
    }

    /// o identificador local do asset: só quando o seletor recebeu a biblioteca (photoLibrary:) ou o item foi criado
    /// pelo identificador, como na Apple
    public let itemIdentifier: String?
    /// o caminho do arquivo do asset (o identificador local no Photos do mOS)
    internal let _caminho: String
    internal let _politica: EncodingDisambiguationPolicy
    /// criado por init(itemIdentifier:): carregar pede acesso à biblioteca
    internal let _pelaBiblioteca: Bool

    internal init(_caminho caminho: String, identificador: String?, politica: EncodingDisambiguationPolicy) {
        _caminho = caminho
        itemIdentifier = identificador
        _politica = politica
        _pelaBiblioteca = false
    }

    /// Um item para um asset já conhecido; o carregamento confere o identificador na biblioteca (pede acesso a ela).
    public init(itemIdentifier: String) {
        self.itemIdentifier = itemIdentifier
        _caminho = itemIdentifier
        _politica = .automatic
        _pelaBiblioteca = true
    }

    /// os tipos em que o item pode ser carregado: o tipo do arquivo pela extensão (sem extensão conhecida, nenhum)
    public var supportedContentTypes: [UTType] {
        let ext = URL(fileURLWithPath: _caminho).pathExtension
        guard !ext.isEmpty, let t = UTType(filenameExtension: ext) else { return [] }
        return [t]
    }

    /// o arquivo do item; para um item pelo identificador, confere antes a biblioteca (autorização e asset)
    internal func _arquivo() throws -> URL {
        if _pelaBiblioteca {
            guard PHPhotoLibrary.authorizationStatus() == 3 else {
                throw _MOSErroFotos.erro(_MOSErroFotos.acessoNegado, "Sem acesso à biblioteca de fotos")
            }
            let r = PHAsset.fetchAssets(withLocalIdentifiers: [_caminho._bridgeToObjectiveC()]._bridgeToObjectiveC(), options: nil)
            guard r.count > 0 else {
                throw _MOSErroFotos.erro(_MOSErroFotos.identificadorNaoEncontrado, "Identificador não encontrado")
            }
        }
        guard FileManager.default.fileExists(atPath: _caminho) else {
            throw _MOSErroFotos.erro(_MOSErroFotos.recursoFaltando, "O arquivo do item não está na biblioteca")
        }
        return URL(fileURLWithPath: _caminho)
    }

    /// Carrega o item como T: nil quando T não importa nenhum dos tipos do item; erro quando o arquivo não pode ser lido.
    public func loadTransferable<T>(type: T.Type) async throws -> sending T? where T: Transferable {
        let tipos = supportedContentTypes
        let aceitos = T.importedContentTypes()
        guard let tipo = tipos.first(where: { t in aceitos.contains(where: { t.conforms(to: $0) }) }) else { return nil }
        let url = try _arquivo()
        return try await T(importing: url, contentType: tipo)
    }

    @discardableResult
    @preconcurrency
    public func loadTransferable<T>(type: T.Type,
                                    completionHandler: @escaping @Sendable (Result<T?, any Error>) -> Void) -> Progress where T: Transferable {
        let p = Progress(totalUnitCount: 1)
        let item = self
        nonisolated(unsafe) let progresso = p
        Task {
            do {
                let v = try await item.loadTransferable(type: T.self)
                progresso.completedUnitCount = 1
                completionHandler(.success(v))
            } catch {
                progresso.completedUnitCount = 1
                completionHandler(.failure(error))
            }
        }
        return p
    }

    public static func == (a: PhotosPickerItem, b: PhotosPickerItem) -> Bool {
        a._caminho == b._caminho && a.itemIdentifier == b.itemIdentifier
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_caminho)
        hasher.combine(itemIdentifier)
    }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

// MARK: - PHLivePhoto

/// O Live Photo chega como o pacote com.apple.live-photo (HEIC + MOV). O Photos do mOS não monta Live Photos
/// (Photos.m: requestLivePhotoWithResourceFileURLs devolve PHPhotosErrorChangeNotSupported); a importação falha
/// com o mesmo erro.
@available(iOS 16.0, macOS 13.0, watchOS 9.0, *)
extension PHLivePhoto: Transferable {
    public static var transferRepresentation: some TransferRepresentation {
        DataRepresentation<PHLivePhoto>(importedContentType: .livePhoto) { _ in
            throw _MOSErroFotos.erro(_MOSErroFotos.mudancaNaoSuportada, "Photos[mOS]: o mOS não monta Live Photo (HEIC + MOV)")
        }
    }
}
