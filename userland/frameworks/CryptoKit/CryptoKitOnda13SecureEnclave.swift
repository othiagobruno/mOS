// mOS — CryptoKit: as chaves pós-quânticas do Secure Enclave (ML-KEM-768/1024 e ML-DSA-65/87) com os nomes da Apple.
// O mOS não tem Secure Enclave: SecureEnclave.isAvailable é false e criar ou abrir uma chave lança
// underlyingCoreCryptoError(-4) (errSecUnimplemented), como as chaves P-256 do Enclave em CryptoKit.swift e como num
// Mac sem o chip. Nenhuma instância chega a existir (o campo Never), então os métodos de instância não são alcançáveis.
#if canImport(ObjectiveC)
import Foundation

private var seErr: CryptoKitError { .underlyingCoreCryptoError(error: -4) }

extension SecureEnclave {
    public enum MLKEM768: Sendable {
        public struct PrivateKey: KEMPrivateKey, Sendable {
            public typealias PublicKey = CryptoKit.MLKEM768.PublicKey
            let never: Never
            public let publicKey: CryptoKit.MLKEM768.PublicKey
            public let dataRepresentation: Data
            public static func generate() throws -> SecureEnclave.MLKEM768.PrivateKey { throw seErr }
            public init(accessControl: SecAccessControl, authenticationContext: LAContext? = nil) throws { throw seErr }
            public init<D: DataProtocol>(dataRepresentation: D, authenticationContext: LAContext? = nil) throws { throw seErr }
            public func decapsulate<D: DataProtocol>(_ encapsulated: D) throws -> SymmetricKey { switch never {} }
        }
    }
    public enum MLKEM1024: Sendable {
        public struct PrivateKey: KEMPrivateKey, Sendable {
            public typealias PublicKey = CryptoKit.MLKEM1024.PublicKey
            let never: Never
            public let publicKey: CryptoKit.MLKEM1024.PublicKey
            public let dataRepresentation: Data
            public static func generate() throws -> SecureEnclave.MLKEM1024.PrivateKey { throw seErr }
            public init(accessControl: SecAccessControl, authenticationContext: LAContext? = nil) throws { throw seErr }
            public init<D: DataProtocol>(dataRepresentation: D, authenticationContext: LAContext? = nil) throws { throw seErr }
            public func decapsulate<D: DataProtocol>(_ encapsulated: D) throws -> SymmetricKey { switch never {} }
        }
    }
    public enum MLDSA65: Sendable {
        public struct PrivateKey: Sendable {
            let never: Never
            public let publicKey: CryptoKit.MLDSA65.PublicKey
            public let dataRepresentation: Data
            public init(accessControl: SecAccessControl, authenticationContext: LAContext? = nil) throws { throw seErr }
            public init<D: DataProtocol>(dataRepresentation: D, authenticationContext: LAContext? = nil) throws { throw seErr }
            public func signature<D: DataProtocol>(for data: D) throws -> Data { switch never {} }
            public func signature<D: DataProtocol, C: DataProtocol>(for data: D, context: C) throws -> Data { switch never {} }
        }
    }
    public enum MLDSA87: Sendable {
        public struct PrivateKey: Sendable {
            let never: Never
            public let publicKey: CryptoKit.MLDSA87.PublicKey
            public let dataRepresentation: Data
            public init(accessControl: SecAccessControl, authenticationContext: LAContext? = nil) throws { throw seErr }
            public init<D: DataProtocol>(dataRepresentation: D, authenticationContext: LAContext? = nil) throws { throw seErr }
            public func signature<D: DataProtocol>(for data: D) throws -> Data { switch never {} }
            public func signature<D: DataProtocol, C: DataProtocol>(for data: D, context: C) throws -> Data { switch never {} }
        }
    }
}
#endif
