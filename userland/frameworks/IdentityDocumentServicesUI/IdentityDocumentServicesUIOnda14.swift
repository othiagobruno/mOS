// mOS — IdentityDocumentServicesUI.framework (Swift, macOS 26): o lado do navegador que apresenta um pedido de
// documento de identidade da web (IdentityDocumentWebPresentmentController) e o lado do app que guarda documentos
// (a extensão IdentityDocumentProvider, com a cena ISO18013MobileDocumentRequestScene e o contexto do pedido).
// Declarações do IdentityDocumentServicesUI.swiftinterface do MacOSX.sdk.
//
// O pedido passa pela interface do sistema (a folha que escolhe o documento), que fala com a extensão do app que o
// guarda; o mOS não tem essa interface nem o direito (entitlement) de navegador que ela exige. Medido no Mac (macOS
// 27.2), num executável sem o direito:
//  - performRequests sem presentationContextProvider ou sem âncora: IdentityDocumentPresentmentError .invalidRequest,
//    "No presentation anchor available."; com âncora e sem delegate: .invalidRequest, "No delegate available.";
//    com os dois: .notEntitled, "The calling process is not entitled." (o delegate não chega a ser chamado);
//  - delegate e presentationContextProvider começam nil e são referências fracas.
// Do lado da extensão, a cena entrega à view um ISO18013MobileDocumentRequestContext com o pedido que o hospedeiro
// mandou; sem hospedeiro (o mOS não tem o da Apple), o contexto chega sem pedido em andamento: request vazio, origem
// nil, e sendResponse lança .invalidRequest.
// tools/build-frameworks-objc.sh (swift-needs: IdentityDocumentServices; iface/SwiftUI.swift)

@_exported import IdentityDocumentServicesUI
import Foundation
import AppKit
import SwiftUI
import ExtensionFoundation
import ExtensionKit
@_spi(MOSIdentityDocument) import IdentityDocumentServices

public typealias IdentityDocumentPresentationAnchor = NSWindow

// ---------------------------------------------------------------- lado do navegador

@MainActor public protocol IdentityDocumentPresentmentControllerPresentationContextProviding: AnyObject {
    @MainActor func presentationAnchorForPresentmentController(
        _ presentmentController: any IdentityDocumentPresentmentControlling) -> IdentityDocumentPresentationAnchor?
}

// os dois protocolos sem requisitos públicos levam um requisito SPI com implementação padrão (o tipo de pedido do
// protocolo da web que o controlador apresenta e o id da cena), como os do IdentityDocumentServices
@MainActor public protocol IdentityDocumentPresentmentControlling {
    @_spi(MOSIdentityDocument)
    var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { get }
}

extension IdentityDocumentPresentmentControlling {
    @_spi(MOSIdentityDocument)
    public var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { nil }
}

@MainActor public protocol IdentityDocumentWebPresentmentControllerDelegate: AnyObject {
    @MainActor func rawRequestsForWebPresentmentController(
        _ webPresentmentController: IdentityDocumentWebPresentmentController) async
        -> [IdentityDocumentWebPresentmentRawRequest]
}

@MainActor final public class IdentityDocumentWebPresentmentController: IdentityDocumentPresentmentControlling {
    @MainActor weak final public var delegate: (any IdentityDocumentWebPresentmentControllerDelegate)?
    @MainActor weak final public var presentationContextProvider:
        (any IdentityDocumentPresentmentControllerPresentationContextProviding)?

    @MainActor public init() {}

    @_spi(MOSIdentityDocument)
    public var _mosTipoDoPedido: IdentityDocumentWebPresentmentRawRequest.RequestType? { .iso18013MobileDocument }

    @MainActor final public func performRequests(_ requests: [any IdentityDocumentWebPresentmentRequest],
                                                 origin: URL) async throws
        -> any IdentityDocumentWebPresentmentResponse {
        _ = (requests, origin)
        guard let p = presentationContextProvider, p.presentationAnchorForPresentmentController(self) != nil else {
            throw IdentityDocumentPresentmentError(code: .invalidRequest,
                                                   debugDescription: "No presentation anchor available.")
        }
        guard delegate != nil else {
            throw IdentityDocumentPresentmentError(code: .invalidRequest, debugDescription: "No delegate available.")
        }
        // a folha do sistema só aceita navegadores com o direito com.apple.developer.web-browser.identity-document
        throw IdentityDocumentPresentmentError(code: .notEntitled,
                                               debugDescription: "The calling process is not entitled.")
    }

    @objc deinit {}
}

extension IdentityDocumentWebPresentmentController: Sendable {}

// ---------------------------------------------------------------- lado da extensão do app

/// um pedido em andamento, entregue pelo hospedeiro à extensão: o pedido cru, a origem e quem recebe a resposta
internal final class _IDSUIPedido: @unchecked Sendable {
    let cru: IdentityDocumentWebPresentmentRawRequest
    let origem: URL?
    let pedido: ISO18013MobileDocumentRequest
    private let trava = _IDSUITrava()
    private var aoResponder: ((Result<ISO18013MobileDocumentResponse, Error>) -> Void)?

    init(cru: IdentityDocumentWebPresentmentRawRequest, origem: URL?, pedido: ISO18013MobileDocumentRequest,
         aoResponder: @escaping (Result<ISO18013MobileDocumentResponse, Error>) -> Void) {
        self.cru = cru
        self.origem = origem
        self.pedido = pedido
        self.aoResponder = aoResponder
    }

    /// entrega a resposta (ou o cancelamento) uma vez só; false se o pedido já foi respondido
    func entregar(_ r: Result<ISO18013MobileDocumentResponse, Error>) -> Bool {
        trava.lock()
        let h = aoResponder
        aoResponder = nil
        trava.unlock()
        guard let h else { return false }
        h(r)
        return true
    }
}

public struct ISO18013MobileDocumentRequestContext: Sendable {
    public let requestingWebsiteOrigin: URL?
    public let request: ISO18013MobileDocumentRequest
    internal let _pedido: _IDSUIPedido?

    internal init(_ p: _IDSUIPedido?) {
        _pedido = p
        requestingWebsiteOrigin = p?.origem
        request = p?.pedido ?? ISO18013MobileDocumentRequest(presentmentRequests: [], requestAuthentications: [])
    }

    /// monta a resposta com o pedido cru (para o app cifrar para o leitor) e a devolve ao hospedeiro
    public func sendResponse(_ responseHandler: @escaping @Sendable (IdentityDocumentWebPresentmentRawRequest) async throws
        -> ISO18013MobileDocumentResponse) async throws {
        guard let p = _pedido else {
            throw IdentityDocumentPresentmentError(code: .invalidRequest, debugDescription: "No request in progress.")
        }
        let r: ISO18013MobileDocumentResponse
        do { r = try await responseHandler(p.cru) } catch {
            _ = p.entregar(.failure(error))
            throw error
        }
        guard p.entregar(.success(r)) else {
            throw IdentityDocumentPresentmentError(code: .cancelled, debugDescription: "The request was cancelled.")
        }
    }

    public func cancel() {
        _ = _pedido?.entregar(.failure(IdentityDocumentPresentmentError(code: .cancelled,
                                                                        debugDescription: "The request was cancelled.")))
    }
}

/// o pedido que o hospedeiro entregou à extensão deste processo (um por vez, como a folha do sistema); receber é a
/// entrada de quem fala o protocolo do hospedeiro, que o mOS ainda não tem
internal enum _IDSUIHospedeiro {
    private static let trava = _IDSUITrava()
    nonisolated(unsafe) private static var _atual: _IDSUIPedido?

    static var atual: _IDSUIPedido? {
        trava.lock(); defer { trava.unlock() }
        return _atual
    }

    static func receber(_ p: _IDSUIPedido?) {
        trava.lock(); defer { trava.unlock() }
        _atual = p
    }
}

@MainActor @preconcurrency public protocol IdentityDocumentRequestScene: AppExtensionScene {
    @_spi(MOSIdentityDocument)
    var _mosIdDaCena: String { get }
}

extension IdentityDocumentRequestScene {
    @_spi(MOSIdentityDocument)
    public var _mosIdDaCena: String { String(describing: Self.self) }
}

@MainActor @preconcurrency public struct ISO18013MobileDocumentRequestScene<Content>: IdentityDocumentRequestScene
    where Content: Sendable, Content: View {
    internal let _content: (ISO18013MobileDocumentRequestContext) -> Content

    @MainActor @preconcurrency public init(@ViewBuilder content: @escaping (ISO18013MobileDocumentRequestContext) -> Content) {
        _content = content
    }

    /// a cena primitiva da extensão: a view do app com o contexto do pedido em andamento; o protocolo XPC com que a
    /// folha do sistema entrega o pedido não existe no mOS, então a cena não aceita conexões
    @MainActor @preconcurrency public var body: some AppExtensionScene {
        let c = _content
        return PrimitiveAppExtensionScene(id: "ISO18013MobileDocumentRequestScene",
                                          content: { c(ISO18013MobileDocumentRequestContext(_IDSUIHospedeiro.atual)) },
                                          onConnection: { _ in false })
    }
}

extension ISO18013MobileDocumentRequestScene: Sendable {}

@MainActor public protocol IdentityDocumentProvider: AppExtension {
    associatedtype Body: IdentityDocumentRequestScene
    @IdentityDocumentRequestSceneBuilder @MainActor var body: Self.Body { get }
    @MainActor func performRegistrationUpdates() async
}

extension IdentityDocumentProvider {
    @MainActor public var configuration: AppExtensionSceneConfiguration { AppExtensionSceneConfiguration(self.body) }
}

/// duas cenas no mesmo corpo: a conexão vai à primeira que tiver a cena pedida
internal struct _IDSUIPar<A: IdentityDocumentRequestScene, B: IdentityDocumentRequestScene>: IdentityDocumentRequestScene {
    let a: A
    let b: B

    /// cena composta: o ExtensionKit lê as cenas por _makeScene, nunca pelo corpo (como as cenas primitivas)
    var body: Never { preconditionFailure("_IDSUIPar é uma cena composta, lida por _makeScene") }

    func _makeScene(with id: String) -> PrimitiveAppExtensionScene? {
        a._makeScene(with: id) ?? b._makeScene(with: id)
    }
}

/// uma cena que pode faltar (if sem else no corpo)
internal struct _IDSUIOpcional<S: IdentityDocumentRequestScene>: IdentityDocumentRequestScene {
    let s: S?

    var body: Never { preconditionFailure("_IDSUIOpcional é uma cena composta, lida por _makeScene") }

    func _makeScene(with id: String) -> PrimitiveAppExtensionScene? { s?._makeScene(with: id) }
}

@resultBuilder @MainActor public struct IdentityDocumentRequestSceneBuilder {
    @MainActor public static func buildBlock(_ scene: some IdentityDocumentRequestScene)
        -> some IdentityDocumentRequestScene { scene }

    @MainActor public static func buildBlock(_ s0: some IdentityDocumentRequestScene,
                                             _ s1: some IdentityDocumentRequestScene)
        -> some IdentityDocumentRequestScene { _IDSUIPar(a: s0, b: s1) }

    @MainActor public static func buildOptional(_ scene: (some IdentityDocumentRequestScene)?)
        -> some IdentityDocumentRequestScene { _IDSUIOpcional(s: scene) }

    @MainActor public static func buildLimitedAvailability(_ scene: some IdentityDocumentRequestScene)
        -> some IdentityDocumentRequestScene { scene }
}

extension IdentityDocumentRequestSceneBuilder: Sendable {}

/// trava simples (pthread_mutex): o Foundation do mOS não traz o NSLock para os overlays
internal final class _IDSUITrava: @unchecked Sendable {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}
