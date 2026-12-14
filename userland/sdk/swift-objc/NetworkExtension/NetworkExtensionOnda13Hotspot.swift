// mOS — overlay Swift do NetworkExtension, onda 13: a configuração de extensão de app do NetworkExtension
// (NEAppExtensionConfiguration, a base das configurações dos provedores no modelo ExtensionFoundation) e o helper de
// hotspot do iOS 26 (os provedores de avaliação e de autenticação, as configurações deles e o NEHotspotManager), com
// as declarações do NetworkExtension.swiftinterface do SDK. No SDK o hotspot é só de iOS/visionOS; aqui fica sem o
// @available(macOS, unavailable). O mOS não tem o serviço de hotspot (nehelper): a configuração do gerenciador fica
// nas preferências do app (NSUserDefaults, chave mOS.NEHotspotManager) e nenhum comando chega aos provedores.
import ExtensionFoundation
import Foundation

// ---------------------------------------------------------------- configuração de extensão

/// a configuração que liga a extensão ao serviço do sistema: aceita as conexões XPC que chegam ao serviço da extensão
/// e as mantém vivas até serem invalidadas (no mOS nenhum serviço de rede do sistema abre essa conexão)
@MainActor @preconcurrency public class NEAppExtensionConfiguration: AppExtensionConfiguration {
    /// o ponto de extensão da configuração (com.apple.networkextension.*)
    nonisolated internal let _tipo: String
    nonisolated private let trava = _NETrava()
    nonisolated(unsafe) private var conexoes: [NSXPCConnection] = []

    nonisolated internal init(_tipo: String) { self._tipo = _tipo }

    nonisolated public func accept(connection: NSXPCConnection) -> Bool {
        trava.com { conexoes.append(connection) }
        connection.resume()
        return true
    }

    @objc deinit {}
}

// ---------------------------------------------------------------- provedores de hotspot

public protocol NEHotspotEvaluationProvider: AppExtension {
    var localizedDisplayName: String { get }
    func start() async -> Bool
    func stop(reason: NEProviderStopReason) async
    func handleCommand(_ command: NEHotspotHelperCommand) async -> NEHotspotHelperResponse
}

extension NEHotspotEvaluationProvider {
    public var configuration: some NEAppExtensionConfiguration {
        NEHotspotEvaluationProviderConfiguration(_tipo: "com.apple.networkextension.hotspot-evaluation")
    }
}

@MainActor @preconcurrency public class NEHotspotEvaluationProviderConfiguration: NEAppExtensionConfiguration {
    @objc deinit {}
}

public protocol NEHotspotAuthenticationProvider: AppExtension {
    func start() async -> Bool
    func stop(reason: NEProviderStopReason) async
    func handleCommand(_ command: NEHotspotHelperCommand) async -> NEHotspotHelperResponse
}

extension NEHotspotAuthenticationProvider {
    public var configuration: some NEAppExtensionConfiguration {
        NEHotspotAuthenticationProviderConfiguration(_tipo: "com.apple.networkextension.hotspot-authentication")
    }
}

@MainActor @preconcurrency public class NEHotspotAuthenticationProviderConfiguration: NEAppExtensionConfiguration {
    @objc deinit {}
}

prefix operator >>

// ---------------------------------------------------------------- NEHotspotManager

final public class NEHotspotManager: @unchecked Sendable {
    private static let _compartilhado = NEHotspotManager()
    public static var shared: NEHotspotManager { _compartilhado }

    public enum Error: Swift.Error, Hashable {
        case internalError
        case configurationNotLoaded
        case configurationInvalid
    }

    private let trava = _NETrava()
    private var carregado = false
    private var cfg = _NEHotspotGravado()

    private init() {}

    @objc deinit {}

    private func com<T>(_ f: () throws -> T) rethrows -> T { try trava.com(f) }

    final public var isEnabled: Bool {
        get { com { cfg.enabled } }
        set { com { cfg.enabled = newValue } }
    }
    final public var evaluationProviderBundleIdentifier: String? {
        get { com { cfg.evaluationProviderBundleIdentifier } }
        set { com { cfg.evaluationProviderBundleIdentifier = newValue } }
    }
    final public var authenticationProviderBundleIdentifier: String? {
        get { com { cfg.authenticationProviderBundleIdentifier } }
        set { com { cfg.authenticationProviderBundleIdentifier = newValue } }
    }
    final public var safariDomains: [String] {
        get { com { cfg.safariDomains } }
        set { com { cfg.safariDomains = newValue } }
    }
    final public var evaluatedSSIDs: [String] {
        get { com { cfg.evaluatedSSIDs } }
        set { com { cfg.evaluatedSSIDs = newValue } }
    }

    private static let chave = "mOS.NEHotspotManager"

    final public func loadFromPreferences() async throws {
        let salvo = _NEPreferencias.ler(NEHotspotManager.chave, _NEHotspotGravado.self)
        com {
            carregado = true
            cfg = salvo ?? _NEHotspotGravado()
        }
    }

    /// gravar exige ter carregado; ligado, exige ao menos um provedor
    final public func saveToPreferences() async throws {
        let novo: _NEHotspotGravado = try com {
            guard carregado else { throw Error.configurationNotLoaded }
            if cfg.enabled && cfg.evaluationProviderBundleIdentifier == nil && cfg.authenticationProviderBundleIdentifier == nil {
                throw Error.configurationInvalid
            }
            return cfg
        }
        _NEPreferencias.gravar(NEHotspotManager.chave, novo)
    }

    final public func removeFromPreferences() async throws {
        try com {
            guard carregado else { throw Error.configurationNotLoaded }
            cfg = _NEHotspotGravado()
        }
        _NEPreferencias.gravar(NEHotspotManager.chave, Optional<_NEHotspotGravado>.none)
    }
}

/// a configuração gravada do helper de hotspot
internal struct _NEHotspotGravado: Codable {
    var enabled = false
    var evaluationProviderBundleIdentifier: String?
    var authenticationProviderBundleIdentifier: String?
    var safariDomains: [String] = []
    var evaluatedSSIDs: [String] = []
}
