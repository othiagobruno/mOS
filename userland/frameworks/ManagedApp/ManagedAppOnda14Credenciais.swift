// mOS — ManagedApp (macOS 27): as senhas, os certificados e as identidades que a organização entrega ao app.
//
// No macOS esses itens chegam pelo gerenciamento declarativo do dispositivo (MDM). O mOS não tem MDM: nenhum item é
// entregue. identifiers entrega a lista vazia e continua aberta (no macOS a sequência manda uma lista nova a cada
// entrega da organização, o que aqui não acontece), e pedir um item por identificador lança
// ManagedAppError.invalidIdentifier, o erro do macOS para um identificador que a organização não entregou.

import Foundation

@available(macOS 27.0, *)
internal func _mosIdentificadoresEntregues() -> AsyncStream<[String]> {
    AsyncStream<[String]> { cont in
        cont.yield([])
    }
}

/// As senhas gerenciadas do app.
@available(macOS 27.0, *)
public class ManagedAppPasswordsProvider {
    public init() {}

    /// Os identificadores das senhas entregues, e as listas seguintes quando a organização muda a entrega.
    public var identifiers: some AsyncSequence<[String], Never> {
        get async { _mosIdentificadoresEntregues() }
    }

    public func password(withIdentifier identifier: String) async throws(ManagedAppError) -> String {
        _ = identifier
        throw .invalidIdentifier
    }
}

/// Os certificados gerenciados do app.
@available(macOS 27.0, *)
public class ManagedAppCertificatesProvider {
    public init() {}

    public var identifiers: some AsyncSequence<[String], Never> {
        get async { _mosIdentificadoresEntregues() }
    }

    public func certificate(withIdentifier identifier: String) async throws(ManagedAppError) -> SecCertificate {
        _ = identifier
        throw .invalidIdentifier
    }
}

/// As identidades (certificado com chave privada) gerenciadas do app.
@available(macOS 27.0, *)
public class ManagedAppIdentitiesProvider {
    public init() {}

    public var identifiers: some AsyncSequence<[String], Never> {
        get async { _mosIdentificadoresEntregues() }
    }

    public func identity(withIdentifier identifier: String) async throws(ManagedAppError) -> SecIdentity {
        _ = identifier
        throw .invalidIdentifier
    }
}
