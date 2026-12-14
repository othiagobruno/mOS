// mOS — LiveCommunicationKit.framework (Swift, macOS 27.2): a assistência ao vivo numa conversa. A extensão do ponto
// "com.apple.conversation-accessibility" prepara um pedido (um URL); quando precisa do usuário (entrar na conta, mais
// dados), o app contêiner abre com a atividade de lançamento e, ao terminar, chama LiveAssistance.returnToCall, que
// retoma o pedido na extensão. Os nomes do ponto de extensão e das chaves são os do macOS 27.2 (medidos).
// tools/build-frameworks-objc.sh

import Foundation
import ExtensionFoundation

public enum LiveAssistance {
    public static let extensionPointName: String = "com.apple.conversation-accessibility"
    public static let containerAppLaunchActivityType: String = "com.apple.conversation-accessibility.container-app-launch"
    public static let containerAppLaunchRequestIDKey: String = "reqUUID"
    public static let containerAppLaunchReasonKey: String = "reason"

    /// o usuário terminou o que o pedido exigia: a extensão que o deixou à espera o retoma
    @MainActor public static func returnToCall(requestID: UUID) {
        guard let (pedido, retoma) = _CentroAssistencia.shared.esperando.removeValue(forKey: requestID) else { return }
        Task { @MainActor in
            // ainda falta o usuário: o pedido volta a esperar o próximo returnToCall
            if case .requiresUserInput? = try? await retoma(pedido) {
                _CentroAssistencia.shared.esperando[pedido.id] = (pedido, retoma)
            }
        }
    }
}

/// os pedidos que uma extensão do processo deixou à espera do usuário
@MainActor final class _CentroAssistencia {
    static let shared = _CentroAssistencia()
    var esperando: [UUID: (LiveAssistanceRequest, (LiveAssistanceRequest) async throws -> LiveAssistanceRequest.Response)] = [:]
}

public struct LiveAssistanceRequest: Sendable, Identifiable {
    public let id: UUID
    public let url: URL

    public enum Response: Sendable {
        case proceed
        case requiresUserInput(reason: LiveAssistanceLaunchReason)
    }

    init(id: UUID, url: URL) {
        self.id = id
        self.url = url
    }
}

public enum LiveAssistanceRequestError: Error, Sendable {
    case cannotFulfill(message: String?)
    case unknown(message: String)
}

public enum LiveAssistanceLaunchReason: String, Sendable {
    case signIn
    case additionalInfo
}

@MainActor public protocol LiveAssistanceExtension: AppExtension {
    func prepareAssistanceRequest(_ request: LiveAssistanceRequest) async throws -> LiveAssistanceRequest.Response
    func resumeRequest(_ request: LiveAssistanceRequest) async throws -> LiveAssistanceRequest.Response
}

@MainActor @preconcurrency public protocol LiveAssistanceExtensionConfiguration: AppExtensionConfiguration {}

/// a configuração padrão de uma extensão de assistência: aceita a conexão do hospedeiro e guarda a extensão, que
/// atende os pedidos (prepara e, quando eles pedem o usuário, espera o returnToCall do app contêiner)
@MainActor struct _ConfiguracaoAssistencia<E: LiveAssistanceExtension>: LiveAssistanceExtensionConfiguration {
    let extensao: E

    nonisolated func accept(connection: NSXPCConnection) -> Bool {
        connection.resume()
        return true
    }

    func prepara(_ r: LiveAssistanceRequest) async throws -> LiveAssistanceRequest.Response {
        let resposta = try await extensao.prepareAssistanceRequest(r)
        if case .requiresUserInput = resposta {
            let e = extensao
            _CentroAssistencia.shared.esperando[r.id] = (r, { try await e.resumeRequest($0) })
        }
        return resposta
    }
}

extension LiveAssistanceExtension {
    @MainActor public var configuration: some LiveAssistanceExtensionConfiguration {
        _ConfiguracaoAssistencia(extensao: self)
    }
}
