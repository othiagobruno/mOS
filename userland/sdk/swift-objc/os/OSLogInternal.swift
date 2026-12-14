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
    let objectArguments = createStorage(capacity: objectCount, type: NSObject?.self)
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

/// os_log com OSLogMessage (macOS 11): o mesmo caminho do Logger.
@_disfavoredOverload @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments") @_alwaysEmitIntoClient
public func os_log(_ message: OSLogMessage) {
    osLogInternal(message, log: .default, type: .default)
}

@_disfavoredOverload @_transparent @_optimize(none) @_semantics("oslog.log_with_level")
public func os_log(_ logLevel: OSLogType = .default, log logObject: OSLog = .default, _ message: OSLogMessage) {
    osLogInternal(message, log: logObject, type: logLevel)
}

/// Um signpost com OSLogMessage (OSSignposter): o mesmo buffer do log, entregue ao _os_signpost_emit_with_name_impl.
/// Com state (endInterval), o intervalo é consumido antes; já fechado, não grava nada. O formato tem de sair constante
/// no chamador, por isso o do beginAnimationInterval (" isAnimation=YES" no fim, como no SDK) tem a própria entrada.
@_transparent
@_alwaysEmitIntoClient
@_optimize(none)
internal func osSignpostInternal(_ type: os_signpost_type_t, _ logObject: OSLog, _ name: StaticString,
                                 _ id: OSSignpostID, _ message: OSLogMessage, state: OSSignpostIntervalState?) {
    let formatStringPointer = _getGlobalStringTablePointer(message.interpolation.formatString)
    osSignpostEmit(type, logObject, name, id, message, state: state, formatStringPointer: formatStringPointer)
}

@_transparent @_optimize(none) @_alwaysEmitIntoClient @_semantics("constant_evaluable")
internal func _mosAnimationFormat(_ formatString: String) -> String {
    var s = ""
    s += formatString
    s += " isAnimation=YES"
    return s
}

@_transparent
@_alwaysEmitIntoClient
@_optimize(none)
internal func osSignpostAnimationInternal(_ logObject: OSLog, _ name: StaticString, _ id: OSSignpostID,
                                          _ message: OSLogMessage) {
    let formatStringPointer = _getGlobalStringTablePointer(_mosAnimationFormat(message.interpolation.formatString))
    osSignpostEmit(.begin, logObject, name, id, message, state: nil, formatStringPointer: formatStringPointer)
}

@_transparent
@_alwaysEmitIntoClient
@_optimize(none)
internal func osSignpostEmit(_ type: os_signpost_type_t, _ logObject: OSLog, _ name: StaticString,
                             _ id: OSSignpostID, _ message: OSLogMessage, state: OSSignpostIntervalState?,
                             formatStringPointer: UnsafePointer<CChar>) {
    let preamble = message.interpolation.preamble
    let argumentCount = message.interpolation.argumentCount
    let bufferSize = message.bufferSize
    let objectCount = message.interpolation.objectArgumentCount
    let stringCount = message.interpolation.stringArgumentCount
    let uint32bufferSize = UInt32(bufferSize)
    let argumentClosures = message.interpolation.arguments.argumentClosures

    if let state, !state._consume() { return }
    guard os_signpost_enabled(logObject) else { return }

    let bufferMemory = UnsafeMutablePointer<UInt8>.allocate(capacity: bufferSize)
    let objectArguments = createStorage(capacity: objectCount, type: NSObject?.self)
    let stringArgumentOwners = createStorage(capacity: stringCount, type: Any.self)

    var currentBufferPosition = bufferMemory
    var objectArgumentsPosition = objectArguments
    var stringArgumentOwnersPosition = stringArgumentOwners
    serialize(preamble, at: &currentBufferPosition)
    serialize(argumentCount, at: &currentBufferPosition)
    argumentClosures.forEach {
        $0(&currentBufferPosition, &objectArgumentsPosition, &stringArgumentOwnersPosition)
    }

    name.withUTF8Buffer { nb in
        _os_signpost_emit_with_name_impl(UnsafeMutableRawPointer(mutating: #dsohandle), logObject, type, id.rawValue,
                                         UnsafeRawPointer(nb.baseAddress!).assumingMemoryBound(to: CChar.self),
                                         formatStringPointer, bufferMemory, uint32bufferSize)
    }

    destroyStorage(objectArguments, count: objectCount)
    destroyStorage(stringArgumentOwners, count: stringCount)
    bufferMemory.deallocate()
}

// MARK: - o resto do .tbd do SDK

/// Monta o buffer de uma mensagem como o Logger faria e o entrega a `assertion` com o formato: é o gancho dos testes
/// do próprio overlay no SDK, público e inline como lá.
@_transparent
@_optimize(none)
public func _checkFormatStringAndBuffer(_ message: OSLogMessage,
                                        with assertion: (String, UnsafeBufferPointer<UInt8>) -> Void) {
    let formatString = message.interpolation.formatString
    let preamble = message.interpolation.preamble
    let argumentCount = message.interpolation.argumentCount
    let bufferSize = message.bufferSize
    let objectCount = message.interpolation.objectArgumentCount
    let stringCount = message.interpolation.stringArgumentCount
    let argumentClosures = message.interpolation.arguments.argumentClosures

    let bufferMemory = UnsafeMutablePointer<UInt8>.allocate(capacity: bufferSize)
    let objectArguments = createStorage(capacity: objectCount, type: NSObject?.self)
    let stringArgumentOwners = createStorage(capacity: stringCount, type: Any.self)

    var currentBufferPosition = bufferMemory
    var objectArgumentsPosition = objectArguments
    var stringArgumentOwnersPosition = stringArgumentOwners
    serialize(preamble, at: &currentBufferPosition)
    serialize(argumentCount, at: &currentBufferPosition)
    argumentClosures.forEach {
        $0(&currentBufferPosition, &objectArgumentsPosition, &stringArgumentOwnersPosition)
    }

    assertion(formatString, UnsafeBufferPointer(start: UnsafePointer(bufferMemory), count: bufferSize))

    destroyStorage(objectArguments, count: objectCount)
    destroyStorage(stringArgumentOwners, count: stringCount)
    bufferMemory.deallocate()
}

/// As formas de antes do macOS 12 (rótulo `using:`). O código inline de apps antigos ainda pode chamá-las; no SDK
/// novo são indisponíveis no fonte, mas continuam exportadas.
@usableFromInline
@available(*, unavailable)
internal func serialize(_ stringValue: String, at bufferPosition: inout UnsafeMutablePointer<UInt8>,
                        using stringStorage: inout ObjectStorage<Any>) {
    serialize(stringValue, at: &bufferPosition, storingStringOwnersIn: &stringStorage)
}

@usableFromInline
@available(*, unavailable)
internal func getNullTerminatedUTF8Pointer(_ stringValue: String,
                                           using stringStorage: inout ObjectStorage<Any>) -> UnsafeRawPointer {
    getNullTerminatedUTF8Pointer(stringValue, storingStringOwnersIn: &stringStorage)
}
