// mOS — overlay Foundation: o resto da API de erros da Apple que o swift-foundation não traz (MachError, os nomes
// antigos do CocoaError, ErrorUserInfoKey, RecoverableError, o CocoaError.error(_:userInfo:url:) da variante ObjC e os
// motivos do URLError). Declarações iguais às do Foundation.swiftinterface do SDK, para os nomes mangled baterem.

// MARK: - nomes antigos (Swift 3) dos códigos do CocoaError

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension CocoaError.Code {
    @available(*, deprecated, renamed: "fileNoSuchFile")
    public static var fileNoSuchFileError: CocoaError.Code { CocoaError.Code.fileNoSuchFile }
    @available(*, deprecated, renamed: "fileLocking")
    public static var fileLockingError: CocoaError.Code { CocoaError.Code.fileLocking }
    @available(*, deprecated, renamed: "fileReadUnknown")
    public static var fileReadUnknownError: CocoaError.Code { CocoaError.Code.fileReadUnknown }
    @available(*, deprecated, renamed: "fileReadNoPermission")
    public static var fileReadNoPermissionError: CocoaError.Code { CocoaError.Code.fileReadNoPermission }
    @available(*, deprecated, renamed: "fileReadInvalidFileName")
    public static var fileReadInvalidFileNameError: CocoaError.Code { CocoaError.Code.fileReadInvalidFileName }
    @available(*, deprecated, renamed: "fileReadCorruptFile")
    public static var fileReadCorruptFileError: CocoaError.Code { CocoaError.Code.fileReadCorruptFile }
    @available(*, deprecated, renamed: "fileReadNoSuchFile")
    public static var fileReadNoSuchFileError: CocoaError.Code { CocoaError.Code.fileReadNoSuchFile }
    @available(*, deprecated, renamed: "fileReadInapplicableStringEncoding")
    public static var fileReadInapplicableStringEncodingError: CocoaError.Code { CocoaError.Code.fileReadInapplicableStringEncoding }
    @available(*, deprecated, renamed: "fileReadUnsupportedScheme")
    public static var fileReadUnsupportedSchemeError: CocoaError.Code { CocoaError.Code.fileReadUnsupportedScheme }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileReadTooLarge")
    public static var fileReadTooLargeError: CocoaError.Code { CocoaError.Code.fileReadTooLarge }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileReadUnknownStringEncoding")
    public static var fileReadUnknownStringEncodingError: CocoaError.Code { CocoaError.Code.fileReadUnknownStringEncoding }
    @available(*, deprecated, renamed: "fileWriteUnknown")
    public static var fileWriteUnknownError: CocoaError.Code { CocoaError.Code.fileWriteUnknown }
    @available(*, deprecated, renamed: "fileWriteNoPermission")
    public static var fileWriteNoPermissionError: CocoaError.Code { CocoaError.Code.fileWriteNoPermission }
    @available(*, deprecated, renamed: "fileWriteInvalidFileName")
    public static var fileWriteInvalidFileNameError: CocoaError.Code { CocoaError.Code.fileWriteInvalidFileName }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileWriteFileExists")
    public static var fileWriteFileExistsError: CocoaError.Code { CocoaError.Code.fileWriteFileExists }
    @available(*, deprecated, renamed: "fileWriteInapplicableStringEncoding")
    public static var fileWriteInapplicableStringEncodingError: CocoaError.Code { CocoaError.Code.fileWriteInapplicableStringEncoding }
    @available(*, deprecated, renamed: "fileWriteUnsupportedScheme")
    public static var fileWriteUnsupportedSchemeError: CocoaError.Code { CocoaError.Code.fileWriteUnsupportedScheme }
    @available(*, deprecated, renamed: "fileWriteOutOfSpace")
    public static var fileWriteOutOfSpaceError: CocoaError.Code { CocoaError.Code.fileWriteOutOfSpace }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileWriteVolumeReadOnly")
    public static var fileWriteVolumeReadOnlyError: CocoaError.Code { CocoaError.Code.fileWriteVolumeReadOnly }
    @available(*, deprecated, renamed: "fileManagerUnmountUnknown")
    public static var fileManagerUnmountUnknownError: CocoaError.Code { CocoaError.Code.fileManagerUnmountUnknown }
    @available(*, deprecated, renamed: "fileManagerUnmountBusy")
    public static var fileManagerUnmountBusyError: CocoaError.Code { CocoaError.Code.fileManagerUnmountBusy }
    @available(*, deprecated, renamed: "keyValueValidation")
    public static var keyValueValidationError: CocoaError.Code { CocoaError.Code.keyValueValidation }
    @available(*, deprecated, renamed: "formatting")
    public static var formattingError: CocoaError.Code { CocoaError.Code.formatting }
    @available(*, deprecated, renamed: "userCancelled")
    public static var userCancelledError: CocoaError.Code { CocoaError.Code.userCancelled }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "featureUnsupported")
    public static var featureUnsupportedError: CocoaError.Code { CocoaError.Code.featureUnsupported }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableNotLoadable")
    public static var executableNotLoadableError: CocoaError.Code { CocoaError.Code.executableNotLoadable }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableArchitectureMismatch")
    public static var executableArchitectureMismatchError: CocoaError.Code { CocoaError.Code.executableArchitectureMismatch }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableRuntimeMismatch")
    public static var executableRuntimeMismatchError: CocoaError.Code { CocoaError.Code.executableRuntimeMismatch }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableLoad")
    public static var executableLoadError: CocoaError.Code { CocoaError.Code.executableLoad }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableLink")
    public static var executableLinkError: CocoaError.Code { CocoaError.Code.executableLink }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListReadCorrupt")
    public static var propertyListReadCorruptError: CocoaError.Code { CocoaError.Code.propertyListReadCorrupt }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListReadUnknownVersion")
    public static var propertyListReadUnknownVersionError: CocoaError.Code { CocoaError.Code.propertyListReadUnknownVersion }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListReadStream")
    public static var propertyListReadStreamError: CocoaError.Code { CocoaError.Code.propertyListReadStream }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListWriteStream")
    public static var propertyListWriteStreamError: CocoaError.Code { CocoaError.Code.propertyListWriteStream }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListWriteInvalid")
    public static var propertyListWriteInvalidError: CocoaError.Code { CocoaError.Code.propertyListWriteInvalid }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "ubiquitousFileUnavailable")
    public static var ubiquitousFileUnavailableError: CocoaError.Code { CocoaError.Code.ubiquitousFileUnavailable }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "ubiquitousFileNotUploadedDueToQuota")
    public static var ubiquitousFileNotUploadedDueToQuotaError: CocoaError.Code { CocoaError.Code.ubiquitousFileNotUploadedDueToQuota }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityHandoffFailed")
    public static var userActivityHandoffFailedError: CocoaError.Code { CocoaError.Code.userActivityHandoffFailed }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityConnectionUnavailable")
    public static var userActivityConnectionUnavailableError: CocoaError.Code { CocoaError.Code.userActivityConnectionUnavailable }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityRemoteApplicationTimedOut")
    public static var userActivityRemoteApplicationTimedOutError: CocoaError.Code { CocoaError.Code.userActivityRemoteApplicationTimedOut }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityHandoffUserInfoTooLarge")
    public static var userActivityHandoffUserInfoTooLargeError: CocoaError.Code { CocoaError.Code.userActivityHandoffUserInfoTooLarge }
    @available(macOS 10.11, iOS 9.0, *)
    @available(*, deprecated, renamed: "coderReadCorrupt")
    public static var coderReadCorruptError: CocoaError.Code { CocoaError.Code.coderReadCorrupt }
    @available(macOS 10.11, iOS 9.0, *)
    @available(*, deprecated, renamed: "coderValueNotFound")
    public static var coderValueNotFoundError: CocoaError.Code { CocoaError.Code.coderValueNotFound }
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension CocoaError {
    @available(*, deprecated, renamed: "fileNoSuchFile")
    public static var fileNoSuchFileError: CocoaError.Code { CocoaError.Code.fileNoSuchFile }
    @available(*, deprecated, renamed: "fileLocking")
    public static var fileLockingError: CocoaError.Code { CocoaError.Code.fileLocking }
    @available(*, deprecated, renamed: "fileReadUnknown")
    public static var fileReadUnknownError: CocoaError.Code { CocoaError.Code.fileReadUnknown }
    @available(*, deprecated, renamed: "fileReadNoPermission")
    public static var fileReadNoPermissionError: CocoaError.Code { CocoaError.Code.fileReadNoPermission }
    @available(*, deprecated, renamed: "fileReadInvalidFileName")
    public static var fileReadInvalidFileNameError: CocoaError.Code { CocoaError.Code.fileReadInvalidFileName }
    @available(*, deprecated, renamed: "fileReadCorruptFile")
    public static var fileReadCorruptFileError: CocoaError.Code { CocoaError.Code.fileReadCorruptFile }
    @available(*, deprecated, renamed: "fileReadNoSuchFile")
    public static var fileReadNoSuchFileError: CocoaError.Code { CocoaError.Code.fileReadNoSuchFile }
    @available(*, deprecated, renamed: "fileReadInapplicableStringEncoding")
    public static var fileReadInapplicableStringEncodingError: CocoaError.Code { CocoaError.Code.fileReadInapplicableStringEncoding }
    @available(*, deprecated, renamed: "fileReadUnsupportedScheme")
    public static var fileReadUnsupportedSchemeError: CocoaError.Code { CocoaError.Code.fileReadUnsupportedScheme }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileReadTooLarge")
    public static var fileReadTooLargeError: CocoaError.Code { CocoaError.Code.fileReadTooLarge }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileReadUnknownStringEncoding")
    public static var fileReadUnknownStringEncodingError: CocoaError.Code { CocoaError.Code.fileReadUnknownStringEncoding }
    @available(*, deprecated, renamed: "fileWriteUnknown")
    public static var fileWriteUnknownError: CocoaError.Code { CocoaError.Code.fileWriteUnknown }
    @available(*, deprecated, renamed: "fileWriteNoPermission")
    public static var fileWriteNoPermissionError: CocoaError.Code { CocoaError.Code.fileWriteNoPermission }
    @available(*, deprecated, renamed: "fileWriteInvalidFileName")
    public static var fileWriteInvalidFileNameError: CocoaError.Code { CocoaError.Code.fileWriteInvalidFileName }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileWriteFileExists")
    public static var fileWriteFileExistsError: CocoaError.Code { CocoaError.Code.fileWriteFileExists }
    @available(*, deprecated, renamed: "fileWriteInapplicableStringEncoding")
    public static var fileWriteInapplicableStringEncodingError: CocoaError.Code { CocoaError.Code.fileWriteInapplicableStringEncoding }
    @available(*, deprecated, renamed: "fileWriteUnsupportedScheme")
    public static var fileWriteUnsupportedSchemeError: CocoaError.Code { CocoaError.Code.fileWriteUnsupportedScheme }
    @available(*, deprecated, renamed: "fileWriteOutOfSpace")
    public static var fileWriteOutOfSpaceError: CocoaError.Code { CocoaError.Code.fileWriteOutOfSpace }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "fileWriteVolumeReadOnly")
    public static var fileWriteVolumeReadOnlyError: CocoaError.Code { CocoaError.Code.fileWriteVolumeReadOnly }
    @available(*, deprecated, renamed: "fileManagerUnmountUnknown")
    public static var fileManagerUnmountUnknownError: CocoaError.Code { CocoaError.Code.fileManagerUnmountUnknown }
    @available(*, deprecated, renamed: "fileManagerUnmountBusy")
    public static var fileManagerUnmountBusyError: CocoaError.Code { CocoaError.Code.fileManagerUnmountBusy }
    @available(*, deprecated, renamed: "keyValueValidation")
    public static var keyValueValidationError: CocoaError.Code { CocoaError.Code.keyValueValidation }
    @available(*, deprecated, renamed: "formatting")
    public static var formattingError: CocoaError.Code { CocoaError.Code.formatting }
    @available(*, deprecated, renamed: "userCancelled")
    public static var userCancelledError: CocoaError.Code { CocoaError.Code.userCancelled }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "featureUnsupported")
    public static var featureUnsupportedError: CocoaError.Code { CocoaError.Code.featureUnsupported }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableNotLoadable")
    public static var executableNotLoadableError: CocoaError.Code { CocoaError.Code.executableNotLoadable }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableArchitectureMismatch")
    public static var executableArchitectureMismatchError: CocoaError.Code { CocoaError.Code.executableArchitectureMismatch }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableRuntimeMismatch")
    public static var executableRuntimeMismatchError: CocoaError.Code { CocoaError.Code.executableRuntimeMismatch }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableLoad")
    public static var executableLoadError: CocoaError.Code { CocoaError.Code.executableLoad }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "executableLink")
    public static var executableLinkError: CocoaError.Code { CocoaError.Code.executableLink }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListReadCorrupt")
    public static var propertyListReadCorruptError: CocoaError.Code { CocoaError.Code.propertyListReadCorrupt }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListReadUnknownVersion")
    public static var propertyListReadUnknownVersionError: CocoaError.Code { CocoaError.Code.propertyListReadUnknownVersion }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListReadStream")
    public static var propertyListReadStreamError: CocoaError.Code { CocoaError.Code.propertyListReadStream }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListWriteStream")
    public static var propertyListWriteStreamError: CocoaError.Code { CocoaError.Code.propertyListWriteStream }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "propertyListWriteInvalid")
    public static var propertyListWriteInvalidError: CocoaError.Code { CocoaError.Code.propertyListWriteInvalid }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "ubiquitousFileUnavailable")
    public static var ubiquitousFileUnavailableError: CocoaError.Code { CocoaError.Code.ubiquitousFileUnavailable }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "ubiquitousFileNotUploadedDueToQuota")
    public static var ubiquitousFileNotUploadedDueToQuotaError: CocoaError.Code { CocoaError.Code.ubiquitousFileNotUploadedDueToQuota }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityHandoffFailed")
    public static var userActivityHandoffFailedError: CocoaError.Code { CocoaError.Code.userActivityHandoffFailed }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityConnectionUnavailable")
    public static var userActivityConnectionUnavailableError: CocoaError.Code { CocoaError.Code.userActivityConnectionUnavailable }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityRemoteApplicationTimedOut")
    public static var userActivityRemoteApplicationTimedOutError: CocoaError.Code { CocoaError.Code.userActivityRemoteApplicationTimedOut }
    @available(macOS 10.10, iOS 8.0, *)
    @available(*, deprecated, renamed: "userActivityHandoffUserInfoTooLarge")
    public static var userActivityHandoffUserInfoTooLargeError: CocoaError.Code { CocoaError.Code.userActivityHandoffUserInfoTooLarge }
    @available(macOS 10.11, iOS 9.0, *)
    @available(*, deprecated, renamed: "coderReadCorrupt")
    public static var coderReadCorruptError: CocoaError.Code { CocoaError.Code.coderReadCorrupt }
    @available(macOS 10.11, iOS 9.0, *)
    @available(*, deprecated, renamed: "coderValueNotFound")
    public static var coderValueNotFoundError: CocoaError.Code { CocoaError.Code.coderValueNotFound }
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension CocoaError {
    /// a forma da variante ObjC: o userInfo aceita qualquer chave (o swift-foundation puro só [String: AnyHashable])
    @_disfavoredOverload
    public static func error(_ code: CocoaError.Code, userInfo: [AnyHashable: Any]? = nil, url: URL? = nil) -> Error {
        var info: [String: Any] = [:]
        if let userInfo {
            for (k, v) in userInfo {
                if let s = k.base as? String { info[s] = v } else if let s = k.base as? NSString { info[_mosString(s)] = v }
            }
        }
        if let url { info["NSURL"] = url }
        return NSError(domain: NSCocoaErrorDomain, code: code.rawValue, userInfo: _mosNSDict(info))
    }
}

// MARK: - _BridgedStoredNSError

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension _BridgedStoredNSError {
    public var hashValue: Int { _nsError.hashValue }
}

// MARK: - MachError (domínio NSMachErrorDomain; o código é o kern_return_t, Darwin.MachErrorCode)

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
public struct MachError: _BridgedStoredNSError {
    public let _nsError: NSError

    public init(_nsError error: NSError) {
        precondition(_mosString(error.domain) == "NSMachErrorDomain")
        _nsError = error
    }

    public static var errorDomain: String { "NSMachErrorDomain" }

    public var hashValue: Int { _nsError.hashValue }

    public typealias Code = MachErrorCode
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension MachErrorCode: _ErrorCodeProtocol {
    public typealias _ErrorType = MachError
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension MachError {
    public static var success: MachError.Code { .success }
    public static var invalidAddress: MachError.Code { .invalidAddress }
    public static var protectionFailure: MachError.Code { .protectionFailure }
    public static var noSpace: MachError.Code { .noSpace }
    public static var invalidArgument: MachError.Code { .invalidArgument }
    public static var failure: MachError.Code { .failure }
    public static var resourceShortage: MachError.Code { .resourceShortage }
    public static var notReceiver: MachError.Code { .notReceiver }
    public static var noAccess: MachError.Code { .noAccess }
    public static var memoryFailure: MachError.Code { .memoryFailure }
    public static var memoryError: MachError.Code { .memoryError }
    public static var alreadyInSet: MachError.Code { .alreadyInSet }
    public static var notInSet: MachError.Code { .notInSet }
    public static var nameExists: MachError.Code { .nameExists }
    public static var aborted: MachError.Code { .aborted }
    public static var invalidName: MachError.Code { .invalidName }
    public static var invalidTask: MachError.Code { .invalidTask }
    public static var invalidRight: MachError.Code { .invalidRight }
    public static var invalidValue: MachError.Code { .invalidValue }
    public static var userReferencesOverflow: MachError.Code { .userReferencesOverflow }
    public static var invalidCapability: MachError.Code { .invalidCapability }
    public static var rightExists: MachError.Code { .rightExists }
    public static var invalidHost: MachError.Code { .invalidHost }
    public static var memoryPresent: MachError.Code { .memoryPresent }
    public static var memoryDataMoved: MachError.Code { .memoryDataMoved }
    public static var memoryRestartCopy: MachError.Code { .memoryRestartCopy }
    public static var invalidProcessorSet: MachError.Code { .invalidProcessorSet }
    public static var policyLimit: MachError.Code { .policyLimit }
    public static var invalidPolicy: MachError.Code { .invalidPolicy }
    public static var invalidObject: MachError.Code { .invalidObject }
    public static var alreadyWaiting: MachError.Code { .alreadyWaiting }
    public static var defaultSet: MachError.Code { .defaultSet }
    public static var exceptionProtected: MachError.Code { .exceptionProtected }
    public static var invalidLedger: MachError.Code { .invalidLedger }
    public static var invalidMemoryControl: MachError.Code { .invalidMemoryControl }
    public static var invalidSecurity: MachError.Code { .invalidSecurity }
    public static var notDepressed: MachError.Code { .notDepressed }
    public static var terminated: MachError.Code { .terminated }
    public static var lockSetDestroyed: MachError.Code { .lockSetDestroyed }
    public static var lockUnstable: MachError.Code { .lockUnstable }
    public static var lockOwned: MachError.Code { .lockOwned }
    public static var lockOwnedSelf: MachError.Code { .lockOwnedSelf }
    public static var semaphoreDestroyed: MachError.Code { .semaphoreDestroyed }
    public static var rpcServerTerminated: MachError.Code { .rpcServerTerminated }
    public static var rpcTerminateOrphan: MachError.Code { .rpcTerminateOrphan }
    public static var rpcContinueOrphan: MachError.Code { .rpcContinueOrphan }
    public static var notSupported: MachError.Code { .notSupported }
    public static var nodeDown: MachError.Code { .nodeDown }
    public static var notWaiting: MachError.Code { .notWaiting }
    public static var operationTimedOut: MachError.Code { .operationTimedOut }
    public static var codesignError: MachError.Code { .codesignError }
    public static var policyStatic: MachError.Code { .policyStatic }
}

// MARK: - ErrorUserInfoKey (Swift 3; hoje as chaves são String)

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
public struct ErrorUserInfoKey: RawRepresentable, _SwiftNewtypeWrapper, Equatable, Hashable, _ObjectiveCBridgeable, Sendable {
    public typealias _ObjectiveCType = NSString
    public init(rawValue: String) { self.rawValue = rawValue }
    public var rawValue: String
    public typealias RawValue = String
}

// os valores são os textos das constantes NS*ErrorKey do NSError.h (computadas: o SDK exporta também o descritor)
@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension ErrorUserInfoKey {
    @available(*, deprecated, renamed: "NSUnderlyingErrorKey")
    public static var underlyingErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSUnderlyingError") }
    @available(*, deprecated, renamed: "NSLocalizedDescriptionKey")
    public static var localizedDescriptionKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSLocalizedDescription") }
    @available(*, deprecated, renamed: "NSLocalizedFailureReasonErrorKey")
    public static var localizedFailureReasonErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSLocalizedFailureReason") }
    @available(*, deprecated, renamed: "NSLocalizedRecoverySuggestionErrorKey")
    public static var localizedRecoverySuggestionErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSLocalizedRecoverySuggestion") }
    @available(*, deprecated, renamed: "NSLocalizedRecoveryOptionsErrorKey")
    public static var localizedRecoveryOptionsErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSLocalizedRecoveryOptions") }
    @available(*, deprecated, renamed: "NSRecoveryAttempterErrorKey")
    public static var recoveryAttempterErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSRecoveryAttempter") }
    @available(*, deprecated, renamed: "NSHelpAnchorErrorKey")
    public static var helpAnchorErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSHelpAnchor") }
    @available(*, deprecated, renamed: "NSStringEncodingErrorKey")
    public static var stringEncodingErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSStringEncodingErrorKey") }
    @available(*, deprecated, renamed: "NSURLErrorKey")
    public static var NSURLErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSURL") }
    @available(*, deprecated, renamed: "NSFilePathErrorKey")
    public static var filePathErrorKey: ErrorUserInfoKey { ErrorUserInfoKey(rawValue: "NSFilePath") }
}

// MARK: - RecoverableError

/// Erro que oferece opções de recuperação ao usuário (o NSError as expõe em NSLocalizedRecoveryOptions)
@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
public protocol RecoverableError: Error {
    var recoveryOptions: [String] { get }
    func attemptRecovery(optionIndex recoveryOptionIndex: Int, resultHandler handler: @escaping (_ recovered: Bool) -> Void)
    func attemptRecovery(optionIndex recoveryOptionIndex: Int) -> Bool
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension RecoverableError {
    /// por padrão, a forma assíncrona chama a síncrona e devolve o resultado no handler
    public func attemptRecovery(optionIndex recoveryOptionIndex: Int, resultHandler handler: @escaping (_ recovered: Bool) -> Void) {
        handler(attemptRecovery(optionIndex: recoveryOptionIndex))
    }
}

// MARK: - URLError: códigos e motivos que faltavam

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension URLError.Code {
    @available(macOS 10.10, iOS 8.0, *)
    public static var backgroundSessionRequiresSharedContainer: URLError.Code { URLError.Code(rawValue: -995) }
}

@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
extension URLError {
    public static var httpTooManyRedirects: Code { .httpTooManyRedirects }
    public static var resourceUnavailable: Code { .resourceUnavailable }
    public static var redirectToNonExistentLocation: Code { .redirectToNonExistentLocation }
    public static var userCancelledAuthentication: Code { .userCancelledAuthentication }
    public static var zeroByteResource: Code { .zeroByteResource }
    public static var cannotDecodeRawData: Code { .cannotDecodeRawData }
    public static var cannotDecodeContentData: Code { .cannotDecodeContentData }
    public static var cannotParseResponse: Code { .cannotParseResponse }
    public static var appTransportSecurityRequiresSecureConnection: Code { .appTransportSecurityRequiresSecureConnection }
    public static var fileIsDirectory: Code { .fileIsDirectory }
    public static var noPermissionsToReadFile: Code { .noPermissionsToReadFile }
    public static var serverCertificateHasBadDate: Code { .serverCertificateHasBadDate }
    public static var serverCertificateUntrusted: Code { .serverCertificateUntrusted }
    public static var serverCertificateHasUnknownRoot: Code { .serverCertificateHasUnknownRoot }
    public static var serverCertificateNotYetValid: Code { .serverCertificateNotYetValid }
    public static var clientCertificateRejected: Code { .clientCertificateRejected }
    public static var clientCertificateRequired: Code { .clientCertificateRequired }
    public static var cannotLoadFromNetwork: Code { .cannotLoadFromNetwork }
    public static var cannotCreateFile: Code { .cannotCreateFile }
    public static var cannotOpenFile: Code { .cannotOpenFile }
    public static var cannotCloseFile: Code { .cannotCloseFile }
    public static var cannotWriteToFile: Code { .cannotWriteToFile }
    public static var cannotRemoveFile: Code { .cannotRemoveFile }
    public static var cannotMoveFile: Code { .cannotMoveFile }
    public static var downloadDecodingFailedMidStream: Code { .downloadDecodingFailedMidStream }
    public static var downloadDecodingFailedToComplete: Code { .downloadDecodingFailedToComplete }
    public static var internationalRoamingOff: Code { .internationalRoamingOff }
    public static var callIsActive: Code { .callIsActive }
    public static var dataNotAllowed: Code { .dataNotAllowed }
    public static var requestBodyStreamExhausted: Code { .requestBodyStreamExhausted }
    public static var backgroundSessionRequiresSharedContainer: Code { .backgroundSessionRequiresSharedContainer }
    public static var backgroundSessionInUseByAnotherProcess: Code { .backgroundSessionInUseByAnotherProcess }
    public static var backgroundSessionWasDisconnected: Code { .backgroundSessionWasDisconnected }

    /// NSURLErrorCancelledReason* (NSURLErrorBackgroundTaskCancelledReasonKey)
    @available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
    public enum BackgroundTaskCancelledReason: Int, Sendable {
        case userForceQuitApplication
        case backgroundUpdatesDisabled
        case insufficientSystemResources
    }

    /// NSURLErrorNetworkUnavailableReason* (NSURLErrorNetworkUnavailableReasonKey)
    @available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
    public enum NetworkUnavailableReason: Int, Sendable {
        case cellular
        case expensive
        case constrained
        case ultraConstrained
    }

    private func _mosInfoInt(_ key: String) -> Int? {
        (_nsError.userInfo.object(forKey: _mosNSString(key)) as? NSNumber)?.intValue
    }

    /// o motivo do cancelamento de uma tarefa em segundo plano, quando o userInfo o traz
    @available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
    public var backgroundTaskCancelledReason: BackgroundTaskCancelledReason? {
        _mosInfoInt("NSURLErrorBackgroundTaskCancelledReasonKey").flatMap(BackgroundTaskCancelledReason.init(rawValue:))
    }

    @available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
    public var networkUnavailableReason: NetworkUnavailableReason? {
        _mosInfoInt("NSURLErrorNetworkUnavailableReasonKey").flatMap(NetworkUnavailableReason.init(rawValue:))
    }

    /// os dados para retomar o download (NSURLSessionDownloadTaskResumeData)
    @available(macOS 10.15, iOS 13.0, tvOS 13.0, watchOS 6.0, *)
    public var downloadTaskResumeData: Data? {
        (_nsError.userInfo.object(forKey: _mosNSString("NSURLSessionDownloadTaskResumeData")) as? NSData).map { $0 as Data }
    }

    /// os dados para retomar o upload (NSURLSessionUploadTaskResumeData)
    @available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
    public var uploadTaskResumeData: Data? {
        (_nsError.userInfo.object(forKey: _mosNSString("NSURLSessionUploadTaskResumeData")) as? NSData).map { $0 as Data }
    }
}
