// mOS — overlay Swift do BrowserEngineKit (onda 14): os processos de extensão de um navegador com motor próprio
// (conteúdo web, renderização e rede), as capacidades de processo, as extensões e o sandbox restrito, com as
// declarações do BrowserEngineKit.swiftinterface do MacOSX.sdk. O monitor de downloads e o ambiente de mídia (só do
// iOS no SDK) estão em BrowserEngineKitOnda14Midia.swift.
//
// Os processos de extensão (.appex com os pontos com.apple.web-browser-engine.*) são lançados pelo ExtensionKit e
// mantidos vivos pelas asserções do RunningBoard; o mOS não tem nenhum dos dois para extensões de motor de navegador.
// O comportamento segue o medido no BrowserEngineKit do Mac (macOS 27.2, num executável sem as extensões):
//  - WebContentProcess/RenderingProcess/NetworkingProcess(bundleIdentifier:onInterruption:) e os métodos ObjC
//    +webContentProcessWithInterruptionHandler:completion: (e os outros dois) falham com NSError do domínio
//    "com.apple.browserEngineKit", código 1, sem userInfo;
//  - ProcessCapability.request() (background, foreground, suspended, _assertion) lança NSError do domínio
//    "com.apple.browser-engine.errorDomain", código 2, "Failed to acquire assertion", com o NSUnderlyingError do
//    domínio "RBSAssertionErrorDomain", código 2 ("Could not find plist for domain attribute" e, para _assertion,
//    "Could not find attribute name in domain plist" como NSLocalizedFailureReason);
//  - RestrictedSandboxRevision.allCases é [revision1, revision2], em ordem crescente.
import Foundation
import ExtensionFoundation

// ---------------------------------------------------------------- erros medidos

internal enum _BEErro {
    static let dominioProcesso = "com.apple.browserEngineKit"
    static let dominioCapacidade = "com.apple.browser-engine.errorDomain"

    /// o processo de extensão não pôde ser lançado (sem a extensão nem o ExtensionKit por baixo)
    static func processo() -> NSError { NSError(domain: dominioProcesso as NSString, code: 1, userInfo: nil) }

    /// a asserção do RunningBoard que a capacidade pede não existe no sistema
    static func assercao(_ c: ProcessCapability) -> NSError {
        var motivo = "Could not find plist for domain attribute"
        if case ._assertion = c { motivo = "Could not find attribute name in domain plist" }
        let base = NSError(domain: "RBSAssertionErrorDomain", code: 2,
                           userInfo: [NSLocalizedFailureReasonErrorKey: motivo as NSString])
        return NSError(domain: dominioCapacidade as NSString, code: 2,
                       userInfo: [NSLocalizedDescriptionKey: "Failed to acquire assertion" as NSString,
                                  NSUnderlyingErrorKey: base])
    }
}

// ---------------------------------------------------------------- sandbox restrito

public enum RestrictedSandboxRevision: CaseIterable, Comparable {
    public static var allCases: [RestrictedSandboxRevision] { [.revision1, .revision2] }

    case revision1
    case revision2

    internal var _ordem: Int {
        switch self {
        case .revision1: return 1
        case .revision2: return 2
        }
    }

    public static func < (lhs: RestrictedSandboxRevision, rhs: RestrictedSandboxRevision) -> Bool {
        lhs._ordem < rhs._ordem
    }

    public typealias AllCases = [RestrictedSandboxRevision]
}

extension RestrictedSandboxRevision: Hashable {}

/// o sandbox restrito que o processo já aplicou: no macOS ele só aperta (uma revisão menor depois de uma maior não
/// afrouxa nada); o mOS não tem o perfil de sandbox do motor, então guarda a revisão vigente para quem consultar
internal enum _BESandbox {
    private static let trava = _BETrava()
    nonisolated(unsafe) private static var vigente: RestrictedSandboxRevision?

    static func aplicar(_ r: RestrictedSandboxRevision) {
        trava.lock()
        defer { trava.unlock() }
        if let v = vigente, v >= r { return }
        vigente = r
    }

    static var revisao: RestrictedSandboxRevision? {
        trava.lock(); defer { trava.unlock() }
        return vigente
    }
}

public protocol RestrictedSandboxAppliable {
    func applyRestrictedSandbox(revision: RestrictedSandboxRevision)
}

extension RestrictedSandboxAppliable {
    public func applyRestrictedSandbox(revision: RestrictedSandboxRevision) { _BESandbox.aplicar(revision) }
}

extension RestrictedSandboxAppliable where Self: WebContentExtension {
    /// o processo de conteúdo web tem o perfil mais fechado; a revisão vale igual
    public func applyRestrictedSandbox(revision: RestrictedSandboxRevision) { _BESandbox.aplicar(revision) }
}

// ---------------------------------------------------------------- extensões

public protocol WebContentExtension: RestrictedSandboxAppliable, AppExtension {
    func handle(xpcConnection: xpc_object_t)
}

public protocol RenderingExtension: RestrictedSandboxAppliable, AppExtension {
    func handle(xpcConnection: xpc_object_t)
}

public protocol NetworkingExtension: RestrictedSandboxAppliable, AppExtension {
    func handle(xpcConnection: xpc_object_t)
}

/// a conexão libXPC por baixo de uma NSXPCConnection (-_xpcConnection, a mesma que o ExtensionKit do macOS lê); uma
/// conexão que não a expõe é recusada
internal func _beEntregar(_ c: NSXPCConnection, _ tratar: (xpc_object_t) -> Void) -> Bool {
    let sel = sel_registerName("_xpcConnection")
    guard c.responds(to: sel), let x = c.perform(sel)?.takeUnretainedValue() as? xpc_object_t else { return false }
    tratar(x)
    return true
}

@MainActor @preconcurrency public struct WebContentExtensionConfiguration: AppExtensionConfiguration {
    nonisolated(unsafe) internal let _tratar: (xpc_object_t) -> Void
    nonisolated internal init(_ tratar: @escaping (xpc_object_t) -> Void) { _tratar = tratar }

    nonisolated public func accept(connection: NSXPCConnection) -> Bool { _beEntregar(connection, _tratar) }
}

extension WebContentExtension {
    public var configuration: WebContentExtensionConfiguration {
        WebContentExtensionConfiguration { self.handle(xpcConnection: $0) }
    }
}

@MainActor @preconcurrency public struct RenderingExtensionConfiguration: AppExtensionConfiguration {
    nonisolated(unsafe) internal let _tratar: (xpc_object_t) -> Void
    nonisolated internal init(_ tratar: @escaping (xpc_object_t) -> Void) { _tratar = tratar }

    nonisolated public func accept(connection: NSXPCConnection) -> Bool { _beEntregar(connection, _tratar) }
}

public enum RenderingExtensionFeature {
    case coreML
}

extension RenderingExtensionFeature: Equatable {}
extension RenderingExtensionFeature: Hashable {}

/// os recursos que a extensão de renderização pediu (o CoreML roda no próprio processo no mOS, sem serviço à parte)
internal enum _BERecursos {
    private static let trava = _BETrava()
    nonisolated(unsafe) private static var ligados: Set<RenderingExtensionFeature> = []

    static func ligar(_ f: RenderingExtensionFeature) {
        trava.lock(); defer { trava.unlock() }
        ligados.insert(f)
    }

    static func ligado(_ f: RenderingExtensionFeature) -> Bool {
        trava.lock(); defer { trava.unlock() }
        return ligados.contains(f)
    }
}

extension RenderingExtension {
    public var configuration: RenderingExtensionConfiguration {
        RenderingExtensionConfiguration { self.handle(xpcConnection: $0) }
    }

    public func enableFeature(_ feature: RenderingExtensionFeature) { _BERecursos.ligar(feature) }
}

@MainActor @preconcurrency public struct NetworkingExtensionConfiguration: AppExtensionConfiguration {
    nonisolated(unsafe) internal let _tratar: (xpc_object_t) -> Void
    nonisolated internal init(_ tratar: @escaping (xpc_object_t) -> Void) { _tratar = tratar }

    nonisolated public func accept(connection: NSXPCConnection) -> Bool { _beEntregar(connection, _tratar) }
}

extension NetworkingExtension {
    public var configuration: NetworkingExtensionConfiguration {
        NetworkingExtensionConfiguration { self.handle(xpcConnection: $0) }
    }
}

// ---------------------------------------------------------------- capacidades

public enum ProcessCapability {
    case background
    case foreground
    case suspended
    case mediaPlaybackAndCapture(environment: MediaEnvironment)
    case screenCapture(environment: MediaEnvironment)

    public struct Grant {
        internal let _estado: _BEConcessao

        public func invalidate() { _estado.invalidar() }

        public var isValid: Bool { _estado.valida }
    }

    case _assertion(domain: String, name: String)
}

/// o estado de uma concessão de capacidade (a asserção do RunningBoard por trás)
internal final class _BEConcessao: @unchecked Sendable {
    private let trava = _BETrava()
    private var _valida = true
    private var aoInvalidar: (() -> Void)?

    init(aoInvalidar: (() -> Void)? = nil) { self.aoInvalidar = aoInvalidar }

    var valida: Bool { trava.lock(); defer { trava.unlock() }; return _valida }

    func invalidar() {
        trava.lock()
        guard _valida else { trava.unlock(); return }
        _valida = false
        let h = aoInvalidar
        aoInvalidar = nil
        trava.unlock()
        h?()
    }
}

extension ProcessCapability {
    /// a capacidade para o próprio processo: uma asserção do RunningBoard, que o mOS não tem
    public func request() throws -> ProcessCapability.Grant { throw _BEErro.assercao(self) }

    /// ativar a captura de mídia do ambiente: a mesma asserção
    public func activate() throws {
        switch self {
        case let .mediaPlaybackAndCapture(e), let .screenCapture(e): try e.activate()
        default: throw _BEErro.assercao(self)
        }
    }

    public func suspend() throws {
        switch self {
        case let .mediaPlaybackAndCapture(e), let .screenCapture(e): try e.suspend()
        default: throw _BEErro.assercao(self)
        }
    }
}

// ---------------------------------------------------------------- classes ObjC dos processos

/// o que há de comum aos três processos de extensão: a conexão libXPC com a extensão e a invalidação
internal final class _BEProcesso: @unchecked Sendable {
    private let trava = _BETrava()
    private var invalido = false
    private var aoInterromper: (() -> Void)?
    private var conexao: xpc_object_t?

    init(conexao: xpc_object_t?, aoInterromper: @escaping () -> Void) {
        self.conexao = conexao
        self.aoInterromper = aoInterromper
    }

    /// uma conexão nova com a extensão; depois do invalidate, ou sem extensão, o erro do framework
    func conectar() throws -> xpc_object_t {
        trava.lock(); defer { trava.unlock() }
        guard !invalido, let c = conexao else { throw _BEErro.processo() }
        return c
    }

    func invalidar() {
        trava.lock()
        invalido = true
        conexao = nil
        aoInterromper = nil
        trava.unlock()
    }

    func conceder(_ c: ProcessCapability, aoInvalidar: (() -> Void)?) throws -> ProcessCapability.Grant {
        trava.lock()
        let morto = invalido
        trava.unlock()
        if morto { throw _BEErro.processo() }
        _ = aoInvalidar
        throw _BEErro.assercao(c)
    }
}

@objc(BEWebContentProcess) public class __BEWebContentProcess: NSObject {
    internal let _p: _BEProcesso
    internal init(_ p: _BEProcesso) { _p = p }

    @objc(webContentProcessWithInterruptionHandler:completion:)
    public static func webContentProcess(interruptionHandler: @escaping () -> Void,
                                         completion: @escaping (__BEWebContentProcess?, NSError?) -> Void) {
        _ = interruptionHandler
        completion(nil, _BEErro.processo())
    }

    @objc(webContentProcessWithBundleID:interruptionHandler:completion:)
    internal static func _webContentProcess(bundleID: String, interruptionHandler: @escaping () -> Void,
                                            completion: @escaping (__BEWebContentProcess?, NSError?) -> Void) {
        _ = (bundleID, interruptionHandler)
        completion(nil, _BEErro.processo())
    }

    @objc(invalidate) public func invalidate() { _p.invalidar() }

    @objc(makeLibXPCConnectionError:) public func makeLibXPCConnection() throws -> xpc_object_t { try _p.conectar() }

    /// -grantCapability:error: (BECapability.h): a mesma asserção que ProcessCapability pede
    @objc(grantCapability:error:) internal func _grantCapability(_ c: BEProcessCapability) throws -> AnyObject {
        _ = try _p.conceder(c._c, aoInvalidar: nil)
        return c
    }

    @objc(grantCapability:error:invalidationHandler:)
    internal func _grantCapability(_ c: BEProcessCapability, invalidationHandler: @escaping () -> Void) throws -> AnyObject {
        _ = try _p.conceder(c._c, aoInvalidar: invalidationHandler)
        return c
    }

    @objc deinit {}
}

@objc(BERenderingProcess) public class __BERenderingProcess: NSObject {
    internal let _p: _BEProcesso
    internal init(_ p: _BEProcesso) { _p = p }

    @objc(renderingProcessWithInterruptionHandler:completion:)
    public static func renderingProcess(interruptionHandler: @escaping () -> Void,
                                        completion: @escaping (__BERenderingProcess?, NSError?) -> Void) {
        _ = interruptionHandler
        completion(nil, _BEErro.processo())
    }

    @objc(renderingProcessWithBundleID:interruptionHandler:completion:)
    internal static func _renderingProcess(bundleID: String, interruptionHandler: @escaping () -> Void,
                                           completion: @escaping (__BERenderingProcess?, NSError?) -> Void) {
        _ = (bundleID, interruptionHandler)
        completion(nil, _BEErro.processo())
    }

    @objc(invalidate) public func invalidate() { _p.invalidar() }

    @objc(makeLibXPCConnectionError:) public func makeLibXPCConnection() throws -> xpc_object_t { try _p.conectar() }

    /// -grantCapability:error: (BECapability.h): a mesma asserção que ProcessCapability pede
    @objc(grantCapability:error:) internal func _grantCapability(_ c: BEProcessCapability) throws -> AnyObject {
        _ = try _p.conceder(c._c, aoInvalidar: nil)
        return c
    }

    @objc(grantCapability:error:invalidationHandler:)
    internal func _grantCapability(_ c: BEProcessCapability, invalidationHandler: @escaping () -> Void) throws -> AnyObject {
        _ = try _p.conceder(c._c, aoInvalidar: invalidationHandler)
        return c
    }

    @objc deinit {}
}

@objc(BENetworkingProcess) public class __BENetworkingProcess: NSObject {
    internal let _p: _BEProcesso
    internal init(_ p: _BEProcesso) { _p = p }

    @objc(networkProcessWithInterruptionHandler:completion:)
    public static func networkProcess(interruptionHandler: @escaping () -> Void,
                                      completion: @escaping (__BENetworkingProcess?, NSError?) -> Void) {
        _ = interruptionHandler
        completion(nil, _BEErro.processo())
    }

    @objc(networkProcessWithBundleID:interruptionHandler:completion:)
    internal static func _networkProcess(bundleID: String, interruptionHandler: @escaping () -> Void,
                                         completion: @escaping (__BENetworkingProcess?, NSError?) -> Void) {
        _ = (bundleID, interruptionHandler)
        completion(nil, _BEErro.processo())
    }

    @objc(invalidate) public func invalidate() { _p.invalidar() }

    @objc(makeLibXPCConnectionError:) public func makeLibXPCConnection() throws -> xpc_object_t { try _p.conectar() }

    /// -grantCapability:error: (BECapability.h): a mesma asserção que ProcessCapability pede
    @objc(grantCapability:error:) internal func _grantCapability(_ c: BEProcessCapability) throws -> AnyObject {
        _ = try _p.conceder(c._c, aoInvalidar: nil)
        return c
    }

    @objc(grantCapability:error:invalidationHandler:)
    internal func _grantCapability(_ c: BEProcessCapability, invalidationHandler: @escaping () -> Void) throws -> AnyObject {
        _ = try _p.conceder(c._c, aoInvalidar: invalidationHandler)
        return c
    }

    @objc deinit {}
}

@objc(BEProcessCapability) public class BEProcessCapability: NSObject {
    internal let _c: ProcessCapability
    internal init(_ c: ProcessCapability) { _c = c }

    @objc(background) internal static func _background() -> BEProcessCapability { .init(.background) }
    @objc(foreground) internal static func _foreground() -> BEProcessCapability { .init(.foreground) }
    @objc(suspended) internal static func _suspended() -> BEProcessCapability { .init(.suspended) }

    @objc(requestWithError:) internal func _request() throws -> AnyObject {
        _ = try _c.request()
        return self
    }

    @objc deinit {}
}

// ---------------------------------------------------------------- processos (Swift)

public struct NetworkingProcess {
    internal let _objc: __BENetworkingProcess

    /// lança a extensão de rede do app (ou a do bundleIdentifier); sem o ExtensionKit de motor de navegador, o erro
    /// medido no Mac
    public init(bundleIdentifier: String? = nil, onInterruption: @escaping () -> Void) async throws {
        _ = (bundleIdentifier, onInterruption)
        throw _BEErro.processo()
    }

    public func makeLibXPCConnection() throws -> xpc_object_t { try _objc.makeLibXPCConnection() }

    public func invalidate() { _objc.invalidate() }
}

public struct WebContentProcess {
    internal let _objc: __BEWebContentProcess

    public init(bundleIdentifier: String? = nil, onInterruption: @escaping () -> Void) async throws {
        _ = (bundleIdentifier, onInterruption)
        throw _BEErro.processo()
    }

    public func makeLibXPCConnection() throws -> xpc_object_t { try _objc.makeLibXPCConnection() }

    public func invalidate() { _objc.invalidate() }
}

public struct RenderingProcess {
    internal let _objc: __BERenderingProcess

    public init(bundleIdentifier: String? = nil, onInterruption: @escaping () -> Void) async throws {
        _ = (bundleIdentifier, onInterruption)
        throw _BEErro.processo()
    }

    public func makeLibXPCConnection() throws -> xpc_object_t { try _objc.makeLibXPCConnection() }

    public func invalidate() { _objc.invalidate() }
}

extension NetworkingProcess {
    /// conceder uma capacidade ao processo de extensão: a asserção do RunningBoard sobre ele
    public func grantCapability(_ capability: ProcessCapability) throws -> ProcessCapability.Grant {
        try _objc._p.conceder(capability, aoInvalidar: nil)
    }

    public func grantCapability(_ capability: ProcessCapability,
                                invalidationHandler: @escaping () -> Void) throws -> ProcessCapability.Grant {
        try _objc._p.conceder(capability, aoInvalidar: invalidationHandler)
    }
}

extension WebContentProcess {
    public func grantCapability(_ capability: ProcessCapability) throws -> ProcessCapability.Grant {
        try _objc._p.conceder(capability, aoInvalidar: nil)
    }

    public func grantCapability(_ capability: ProcessCapability,
                                invalidationHandler: @escaping () -> Void) throws -> ProcessCapability.Grant {
        try _objc._p.conceder(capability, aoInvalidar: invalidationHandler)
    }
}

extension RenderingProcess {
    public func grantCapability(_ capability: ProcessCapability) throws -> ProcessCapability.Grant {
        try _objc._p.conceder(capability, aoInvalidar: nil)
    }

    public func grantCapability(_ capability: ProcessCapability,
                                invalidationHandler: @escaping () -> Void) throws -> ProcessCapability.Grant {
        try _objc._p.conceder(capability, aoInvalidar: invalidationHandler)
    }
}

// ---------------------------------------------------------------- acessibilidade

extension NSObject {
    /// o tamanho em pixels da imagem que o elemento de acessibilidade representa (o -browserAccessibilityImageDataSize
    /// que o motor implementa no elemento); .zero quando ele não representa uma imagem
    public var browserAccessibilityImageDataSize: CGSize {
        let sel = sel_registerName("browserAccessibilityImageDataSize")
        guard responds(to: sel), let v = __browserAccessibilityImageDataSize() else { return .zero }
        return v.sizeValue
    }
}

// ---------------------------------------------------------------- trava

/// trava simples (pthread_mutex): o Foundation do mOS não traz o NSLock para os overlays
internal final class _BETrava: @unchecked Sendable {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}
