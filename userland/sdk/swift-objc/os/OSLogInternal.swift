// mOS — o caminho de um Logger.log(...) até o log unificado, como no SDK: inline no chamador (@_alwaysEmitIntoClient).
// O OSLogMessage, o OSLogInterpolation e o OSLogArguments vêm de userland/third_party/swift-oslog (protótipo do projeto
// Swift, com o mesmo layout @frozen do SDK). O chamador monta o buffer (preâmbulo, número de argumentos e os
// argumentos serializados) e o entrega ao _os_log_impl do libSystem (oslog.c), que o decodifica com o formato.

import ObjectiveC

@_transparent
@_alwaysEmitIntoClient
@_optimize(none)
internal func osLogInternal(_ message: OSLogMessage, log logObject: OSLog, type logLevel: OSLogType) {
    let formatString = message.interpolation.formatString
    let preamble = message.interpolation.preamble
    let argumentCount = message.interpolation.argumentCount
    let bufferSize = message.bufferSize
    let objectCount = message.interpolation.objectArgumentCount
    let stringCount = message.interpolation.stringArgumentCount
    let uint32bufferSize = UInt32(bufferSize)
    let argumentClosures = message.interpolation.arguments.argumentClosures
    let formatStringPointer = _getGlobalStringTablePointer(formatString)

    guard os_log_type_enabled(logObject, logLevel) != 0 else { return }

    let bufferMemory = UnsafeMutablePointer<UInt8>.allocate(capacity: bufferSize)
    let objectArguments = createStorage(capacity: objectCount, type: NSObject.self)
    let stringArgumentOwners = createStorage(capacity: stringCount, type: Any.self)

    var currentBufferPosition = bufferMemory
    var objectArgumentsPosition = objectArguments
    var stringArgumentOwnersPosition = stringArgumentOwners
    serialize(preamble, at: &currentBufferPosition)
    serialize(argumentCount, at: &currentBufferPosition)
    argumentClosures.forEach {
        $0(&currentBufferPosition, &objectArgumentsPosition, &stringArgumentOwnersPosition)
    }

    _os_log_impl(UnsafeMutableRawPointer(mutating: #dsohandle), logObject, logLevel, formatStringPointer,
                 bufferMemory, uint32bufferSize)

    destroyStorage(objectArguments, count: objectCount)
    destroyStorage(stringArgumentOwners, count: stringCount)
    bufferMemory.deallocate()
}

/// os_log(_:log:_:) com OSLogMessage (macOS 11): o mesmo caminho do Logger.
@_transparent
@_optimize(none)
@_semantics("oslog.requires_constant_arguments")
public func os_log(_ logLevel: OSLogType = .default, log logObject: OSLog = .default, _ message: OSLogMessage) {
    osLogInternal(message, log: logObject, type: logLevel)
}

/// Quantos argumentos uma mensagem de log aceita (limite do formato do log unificado).
public var maxOSLogArgumentCount: UInt8 { return 48 }
