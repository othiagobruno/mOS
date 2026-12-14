// mOS — parte Swift do StoreKit.framework (StoreKit 2), no mesmo binário que a parte ObjC
// (userland/frameworks/StoreKit/StoreKit.m), como no macOS. Nomes e assinaturas do StoreKit.swiftinterface do SDK;
// o código é do mOS. O mOS não tem App Store: nada aqui fabrica compra ou recibo. Pedir a transação do app ou
// atualizá-la falha com StoreKitError.unsupported, o erro do StoreKit para "este dispositivo não tem essa API", e o
// app segue o caminho que ele mesmo tem para quando a App Store não responde.
import Foundation

// MARK: - VerificationResult

@available(macOS 12.0, *)
@frozen public enum VerificationResult<SignedType> {
    case unverified(SignedType, VerificationResult<SignedType>.VerificationError)
    case verified(SignedType)

    /// O valor assinado se passou na verificação; senão lança o erro dela.
    public var payloadValue: SignedType {
        get throws {
            switch self {
            case .verified(let v): return v
            case .unverified(_, let e): throw e
            }
        }
    }

    /// O valor assinado, verificado ou não.
    public var unsafePayloadValue: SignedType {
        switch self {
        case .verified(let v): return v
        case .unverified(let v, _): return v
        }
    }
}

@available(macOS 12.0, *)
extension VerificationResult {
    public enum VerificationError: Error {
        case revokedCertificate
        case invalidCertificateChain
        case invalidDeviceVerification
        case invalidEncoding
        case invalidSignature
        case missingRequiredProperties
    }
}

@available(macOS 12.0, *)
extension VerificationResult: Equatable where SignedType: Equatable {}

@available(macOS 12.0, *)
extension VerificationResult: Hashable where SignedType: Hashable {}

// MARK: - StoreKitError

@available(macOS 12.0, *)
public enum StoreKitError: Error {
    case unknown
    case userCancelled
    case networkError(URLError)
    case systemError(any Error)
    case notAvailableInStorefront
    case notEntitled
    case unsupported
    case invalidPresentationContext
}

@available(macOS 12.0, *)
extension StoreKitError: Sendable {}

// MARK: - AppTransaction

@available(macOS 13.0, *)
public struct AppTransaction: Sendable {
    public let appID: UInt64?
    public let appVersion: String
    public let appVersionID: UInt64?
    public let bundleID: String
    public let originalAppVersion: String
    public let originalPurchaseDate: Date
    public let preorderDate: Date?
    public let deviceVerification: Data
    public let deviceVerificationNonce: UUID
    public let signedDate: Date

    /// A transação de compra do app, assinada pela App Store. Sem App Store no mOS, não há o que devolver.
    public static var shared: VerificationResult<AppTransaction> {
        get async throws { throw StoreKitError.unsupported }
    }

    /// Pede à App Store uma transação nova (no macOS pode pedir login). Sem App Store no mOS, falha.
    public static func refresh() async throws -> VerificationResult<AppTransaction> {
        throw StoreKitError.unsupported
    }
}
