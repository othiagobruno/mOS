// mOS — overlay Swift "os" da variante com interop ObjC (docs/swift-objc-runtime.md, fase 3), com os nomes do SDK
// da Apple: OSLog (= OS_os_log), os_log(_:dso:log:_:_:) e os tipos de OSLogType. Como no libSystem do mOS
// (oslog.c), tudo vai ao log unificado (logd); debug só com perfil de debug, como no macOS.

@_exported import os
import Darwin

extension OSLogType {
    public static var `default`: OSLogType { OSLogType(rawValue: 0x00) }
    public static var info: OSLogType { OSLogType(rawValue: 0x01) }
    public static var debug: OSLogType { OSLogType(rawValue: 0x02) }
    public static var error: OSLogType { OSLogType(rawValue: 0x10) }
    public static var fault: OSLogType { OSLogType(rawValue: 0x11) }
}

// Calculadas, com o valor guardado à parte: o SILGen não emite descritor de propriedade (MV) para um static
// armazenado numa extensão, e o .tbd do SDK exporta os dois.
private let _mosOSLogDefault: OSLog = unsafeBitCast(_mos_os_log_default(), to: OSLog.self)
private let _mosOSLogDisabled: OSLog = unsafeBitCast(_mos_os_log_disabled(), to: OSLog.self)
extension OSLog {
    public static var `default`: OSLog { _mosOSLogDefault }
    public static var disabled: OSLog { _mosOSLogDisabled }
}

/// OSLog(subsystem:category:) do SDK; aqui uma função, porque a classe só existe para o runtime
public func _mosOSLog(subsystem: String, category: String) -> OSLog { os_log_create(subsystem, category) }

// MARK: - OSLog.Category e OSLog(subsystem:category: Category)

extension OSLog {
    /// categorias especiais do SDK (o rawValue é o nome que o os_log_create recebe)
    public struct Category {
        public let rawValue: String
        public init(rawValue: String) { self.rawValue = rawValue }
        public static var pointsOfInterest: Category { Category(rawValue: "PointsOfInterest") }
        public static var dynamicTracing: Category { Category(rawValue: "DynamicTracing") }
        public static var dynamicStackTracing: Category { Category(rawValue: "DynamicStackTracing") }
    }

    /// OSLog(subsystem:category:) com uma Category. O OS_os_log é a classe do libSystem (sem init designado que o
    /// Swift enxergue), então o inicializador é este método com o nome do inicializador da Apple: a convenção é a
    /// mesma (argumentos, o metatipo em self, objeto +1 na volta).
    @_silgen_name("$sSo9OS_os_logC0B0E9subsystem8categoryABSS_AbCE8CategoryVtcfC")
    public static func _mosMake(subsystem: String, category: Category) -> OSLog {
        os_log_create(subsystem, category.rawValue)
    }

    /// OSLog(subsystem:category:) com a categoria em String, pelo mesmo caminho (nome do inicializador da Apple)
    @_silgen_name("$sSo9OS_os_logC0B0E9subsystem8categoryABSS_SStcfC")
    public static func _mosMake(subsystem: String, category: String) -> OSLog {
        os_log_create(subsystem, category)
    }
}

// MARK: - OSSignpostID

public struct OSSignpostID: Equatable, Comparable, Hashable {
    public let rawValue: UInt64
    public init(_ value: UInt64) { rawValue = value }
    /// um identificador novo e único no processo (o os_signpost_id_generate da Apple também é por processo)
    public init(log: OSLog) {
        var v: UInt64
        repeat { v = UInt64(bitPattern: Int64(_mosSignpostNext.add())) } while v == 0 || v == ~0
        rawValue = v
    }
    public init(log: OSLog, object: AnyObject) { rawValue = UInt64(UInt(bitPattern: ObjectIdentifier(object).hashValue)) }
    public static var exclusive: OSSignpostID { OSSignpostID(0xEEEE_B0B5_B2B2_EEEE) }
    public static var invalid: OSSignpostID { OSSignpostID(~0) }
    public static var null: OSSignpostID { OSSignpostID(0) }
    public static func < (a: OSSignpostID, b: OSSignpostID) -> Bool { a.rawValue < b.rawValue }
}

internal final class _MOSCounter {
    private var value: Int = 0
    private let mutex: UnsafeMutablePointer<pthread_mutex_t> = {
        let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
        pthread_mutex_init(m, nil)
        return m
    }()
    func add() -> Int { pthread_mutex_lock(mutex); value += 1; let v = value; pthread_mutex_unlock(mutex); return v }
}
internal let _mosSignpostNext = _MOSCounter()

/// Formata no estilo do os_log: %{public}/%{private} somem; cada especificador consome um argumento,
/// impresso pela descrição Swift dele (cobre %d %s %@ %f %ld %lu %x...).
@usableFromInline
internal func _mosFormat(_ format: StaticString, _ args: [CVarArg]) -> String {
    _mosFormat(UnsafeBufferPointer(start: format.utf8Start, count: format.utf8CodeUnitCount), args)
}

internal func _mosFormat(_ bytes: UnsafeBufferPointer<UInt8>, _ args: [CVarArg]) -> String {
    var out = ""
    var it = args.makeIterator()
    var i = 0
    var lit: [UInt8] = []
    func flush() { if !lit.isEmpty { out += String(decoding: lit, as: UTF8.self); lit.removeAll() } }
    while i < bytes.count {
        let c = bytes[i]
        if c != UInt8(ascii: "%") { lit.append(c); i += 1; continue }
        i += 1
        if i < bytes.count && bytes[i] == UInt8(ascii: "%") { lit.append(c); i += 1; continue }
        if i < bytes.count && bytes[i] == UInt8(ascii: "{") {
            while i < bytes.count && bytes[i] != UInt8(ascii: "}") { i += 1 }
            i += 1
        }
        // flags, largura, precisão, tamanho, conversão
        while i < bytes.count {
            let s = bytes[i]
            i += 1
            let isConv = (s >= UInt8(ascii: "a") && s <= UInt8(ascii: "z") && !"hlqjztL".utf8.contains(s)) || s == UInt8(ascii: "@") || s == UInt8(ascii: "X") || s == UInt8(ascii: "E") || s == UInt8(ascii: "G")
            if isConv { break }
        }
        flush()
        if let a = it.next() { out += "\(a)" }
    }
    flush()
    return out
}

public func os_log(_ type: OSLogType, dso: UnsafeRawPointer = #dsohandle, log: OSLog = .default,
                   _ message: StaticString, _ args: CVarArg...) {
    _mosEmit(log, type, _mosFormat(message, args))   // como no macOS: vai ao log unificado no nível pedido
}

public func os_log(_ message: StaticString, dso: UnsafeRawPointer? = #dsohandle, log: OSLog = .default,
                   type: OSLogType = .default, _ args: CVarArg...) {
    _mosEmit(log, type, _mosFormat(message, args))
}

// MARK: - Logger (o que o swift-foundation e os apps usam; como o MOSos do caminho sem ObjC: erro/falha no stderr)

/// Uma linha no log unificado (oslog.c -> logd), pelo mesmo _os_log_impl que o código inlinado dos apps chama:
/// formato "%{public}s" e um buffer com um argumento string (descritor 0x22: tipo 2 << 4 | público).
@usableFromInline internal func _mosEmit(_ log: OSLog, _ type: OSLogType, _ text: String) {
    guard os_log_type_enabled(log, type) != 0 else { return }
    text.withCString { cs in
        var buf = [UInt8](repeating: 0, count: 12)
        buf[0] = 2
        buf[1] = 1
        buf[2] = 0x22
        buf[3] = 8
        withUnsafeBytes(of: UInt(bitPattern: cs)) { for i in 0..<8 { buf[4 + i] = $0[i] } }
        buf.withUnsafeMutableBufferPointer { b in
            "%{public}s".withCString { fmt in _os_log_impl(nil, log, type, fmt, b.baseAddress, 12) }
        }
    }
}

/// Logger (macOS 11): o OSLog do subsistema e da categoria; cada nível vai ao log unificado com o tipo do os_log.
public struct Logger: @unchecked Sendable {
    @usableFromInline internal let logObject: OSLog
    public init(subsystem: String, category: String) { logObject = os_log_create(subsystem, category) }
    public init(_ logObj: OSLog) { logObject = logObj }
    public init() { logObject = .default }

    public func isEnabled(type: OSLogType) -> Bool { os_log_type_enabled(logObject, type) != 0 }
    public static var disabled: Logger { Logger(OSLog.disabled) }

    // como no SDK: inline no chamador, que monta o buffer de argumentos (OSLogMessage do third_party/swift-oslog)
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func log(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .default) }
    @_transparent @_optimize(none) @_semantics("oslog.log_with_level")
    public func log(level: OSLogType, _ message: OSLogMessage) { osLogInternal(message, log: logObject, type: level) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func trace(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .debug) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func debug(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .debug) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func info(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .info) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func notice(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .default) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func warning(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .error) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func error(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .error) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func critical(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .fault) }
    @_transparent @_optimize(none) @_semantics("oslog.requires_constant_arguments")
    public func fault(_ message: OSLogMessage) { osLogInternal(message, log: logObject, type: .fault) }
}

// MARK: - Signposts (os/signpost.h e OSSignposter do macOS 12)
// Sem um coletor (Instruments), os_signpost_enabled é falso, como no macOS fora de um trace: os intervalos guardam o
// estado (aberto/fechado) e nada é gravado. Com um coletor ligado, o texto vai pelo _os_signpost_emit_with_name_impl.

extension os_signpost_type_t {
    public static var event: os_signpost_type_t { os_signpost_type_t(rawValue: 0x00) }
    public static var begin: os_signpost_type_t { os_signpost_type_t(rawValue: 0x01) }
    public static var end: os_signpost_type_t { os_signpost_type_t(rawValue: 0x02) }
}

@usableFromInline internal func _mosSignpost(_ type: os_signpost_type_t, _ dso: UnsafeRawPointer?, _ log: OSLog,
                                             _ name: StaticString, _ id: OSSignpostID, _ text: String) {
    guard os_signpost_enabled(log) else { return }
    text.withCString { cs in
        var buf = [UInt8](repeating: 0, count: 12)
        buf[0] = 2; buf[1] = 1; buf[2] = 0x22; buf[3] = 8
        withUnsafeBytes(of: UInt(bitPattern: cs)) { for i in 0..<8 { buf[4 + i] = $0[i] } }
        buf.withUnsafeMutableBufferPointer { b in
            name.withUTF8Buffer { nb in
                let np = UnsafeRawPointer(nb.baseAddress!).assumingMemoryBound(to: CChar.self)
                "%{public}s".withCString { fmt in
                    _os_signpost_emit_with_name_impl(UnsafeMutableRawPointer(mutating: dso), log, type, id.rawValue, np, fmt, b.baseAddress, 12)
                }
            }
        }
    }
}

public func os_signpost(_ type: os_signpost_type_t, dso: UnsafeRawPointer = #dsohandle, log: OSLog, name: StaticString,
                        signpostID: OSSignpostID = .exclusive) {
    _mosSignpost(type, dso, log, name, signpostID, "")
}
public func os_signpost(_ type: os_signpost_type_t, dso: UnsafeRawPointer = #dsohandle, log: OSLog, name: StaticString,
                        signpostID: OSSignpostID = .exclusive, _ format: StaticString, _ arguments: CVarArg...) {
    guard os_signpost_enabled(log) else { return }
    _mosSignpost(type, dso, log, name, signpostID, _mosFormat(format, arguments))
}

public enum OSSignpostError: Error {
    case doubleEnd
    case none
    /// a mensagem de fechar um intervalo duas vezes; inline no chamador, como no SDK (que exporta o descritor)
    @_transparent @_alwaysEmitIntoClient
    public static var doubleEndErrorString: String {
        @_transparent get { return "[Erro] intervalo já encerrado" }
    }
}

/// os_signpost(.animationBegin, ...): o começo de um intervalo de animação (o Instruments mostra no trilho de
/// animações). Vira um .begin com "isAnimation=YES" no fim do formato, como no macOS.
public enum OSSignpostAnimationBegin {
    case animationBegin
}

extension OSLog {
    /// se um coletor (Instruments) está gravando signposts deste log; sem coletor, falso como no macOS
    public var signpostsEnabled: Bool { os_signpost_enabled(self) }
}

/// O formato chega pronto: o AnimationFormatString (e o os_signpost sem formato) já põe o " isAnimation=YES" no fim
/// em tempo de compilação, no código do app; aqui não se acrescenta de novo.
@usableFromInline
internal func animationBeginSignpostHelper(dso: UnsafeRawPointer, log: OSLog, name: StaticString, signpostID: OSSignpostID,
                                           formatStringPointer: UnsafePointer<CChar>, arguments: [CVarArg]) {
    guard os_signpost_enabled(log) else { return }
    let n = strlen(formatStringPointer)
    let text = formatStringPointer.withMemoryRebound(to: UInt8.self, capacity: n) {
        _mosFormat(UnsafeBufferPointer(start: $0, count: n), arguments)
    }
    _mosSignpost(.begin, dso, log, name, signpostID, text)
}

/// O formato de os_signpost(.animationBegin, ..., "formato", args): um literal que ganha " isAnimation=YES" no fim e
/// vai para a tabela de strings do app, como no SDK.
public enum AnimationFormatString {
    @inlinable @_optimize(none) @_semantics("constant_evaluable")
    internal static func constructOSLogInterpolation(_ formatString: String) -> OSLogInterpolation {
        var s = OSLogInterpolation(literalCapacity: 1, interpolationCount: 0)
        s.formatString += formatString
        s.formatString += " isAnimation=YES"
        return s
    }

    @frozen public struct OSLogMessage: ExpressibleByStringLiteral {
        @usableFromInline internal var formatStringPointer: UnsafePointer<CChar>

        @_transparent public init(stringLiteral value: String) {
            let message = os.OSLogMessage(stringInterpolation: constructOSLogInterpolation(value))
            let formatString = message.interpolation.formatString
            formatStringPointer = _getGlobalStringTablePointer(formatString)
        }
    }
}

@_transparent
public func os_signpost(_ animationBegin: OSSignpostAnimationBegin, dso: UnsafeRawPointer = #dsohandle, log: OSLog,
                        name: StaticString, signpostID: OSSignpostID = .exclusive,
                        _ format: AnimationFormatString.OSLogMessage, _ arguments: CVarArg...) {
    animationBeginSignpostHelper(dso: dso, log: log, name: name, signpostID: signpostID,
                                 formatStringPointer: format.formatStringPointer, arguments: arguments)
}

@_transparent
public func os_signpost(_ animationBegin: OSSignpostAnimationBegin, dso: UnsafeRawPointer = #dsohandle, log: OSLog,
                        name: StaticString, signpostID: OSSignpostID = .exclusive) {
    let formatStringPointer = _getGlobalStringTablePointer("isAnimation=YES")
    animationBeginSignpostHelper(dso: dso, log: log, name: name, signpostID: signpostID,
                                 formatStringPointer: formatStringPointer, arguments: [])
}

// os_log_type_t com o nome do C: indisponível no Swift (o SDK manda usar OSLogType.x), mas o .tbd exporta os getters
@available(*, unavailable, renamed: "OSLogType.default")
public var OS_LOG_TYPE_DEFAULT: OSLogType { .default }
@available(*, unavailable, renamed: "OSLogType.info")
public var OS_LOG_TYPE_INFO: OSLogType { .info }
@available(*, unavailable, renamed: "OSLogType.debug")
public var OS_LOG_TYPE_DEBUG: OSLogType { .debug }
@available(*, unavailable, renamed: "OSLogType.error")
public var OS_LOG_TYPE_ERROR: OSLogType { .error }
@available(*, unavailable, renamed: "OSLogType.fault")
public var OS_LOG_TYPE_FAULT: OSLogType { .fault }

/// Estado de um intervalo de OSSignposter: o id e se ainda está aberto (fechar duas vezes é OSSignpostError.doubleEnd).
/// Não é final, como no SDK: o código inlinado dos apps chama _hasValue e encode pelo dispatch thunk.
public class OSSignpostIntervalState: Codable, @unchecked Sendable {
    public let signpostID: OSSignpostID
    let _open: OSAllocatedUnfairLock<Bool>
    public init(id: OSSignpostID, isOpen: Bool) {
        signpostID = id
        _open = OSAllocatedUnfairLock(uncheckedState: isOpen)
    }
    public static func beginState(id: OSSignpostID) -> OSSignpostIntervalState { OSSignpostIntervalState(id: id, isOpen: true) }
    /// o código inlinado dos apps confere o estado por aqui (id igual e aberto/fechado igual)
    public func _hasValue(id: OSSignpostID, isOpen: Bool) -> Bool {
        signpostID == id && _open.withLockUnchecked { $0 } == isOpen
    }
    /// fecha; devolve se estava aberto
    @usableFromInline func _consume() -> Bool { _open.withLockUnchecked { o in let was = o; o = false; return was } }
    enum CodingKeys: String, CodingKey { case id, isOpen }
    public required init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        signpostID = OSSignpostID(try c.decode(UInt64.self, forKey: .id))
        _open = OSAllocatedUnfairLock(uncheckedState: try c.decode(Bool.self, forKey: .isOpen))
    }
    public func encode(to encoder: Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(signpostID.rawValue, forKey: .id)
        try c.encode(_open.withLockUnchecked { $0 }, forKey: .isOpen)
    }
}

/// O código inlinado de endInterval chama isto quando o estado já não está aberto: consome e devolve o erro.
public func checkForErrorAndConsumeState(state: OSSignpostIntervalState) -> OSSignpostError {
    _ = state._consume()
    return .doubleEnd
}

public struct OSSignposter: @unchecked Sendable {
    public let logHandle: OSLog
    public init(subsystem: String, category: String) { logHandle = os_log_create(subsystem, category) }
    public init(subsystem: String, category: OSLog.Category) { logHandle = os_log_create(subsystem, category.rawValue) }
    public init(logger: Logger) { logHandle = logger.logObject }
    public init(logHandle: OSLog) { self.logHandle = logHandle }
    /// o signposter do log padrão (OSLog.default)
    public init() { logHandle = .default }
    public static var disabled: OSSignposter { OSSignposter(logHandle: .disabled) }
    public var isEnabled: Bool { os_signpost_enabled(logHandle) }

    public func makeSignpostID() -> OSSignpostID { OSSignpostID(log: logHandle) }
    public func makeSignpostID(from object: AnyObject) -> OSSignpostID { OSSignpostID(log: logHandle, object: object) }

    public func emitEvent(_ name: StaticString, id: OSSignpostID = .exclusive) {
        _mosSignpost(.event, nil, logHandle, name, id, "")
    }
    @_transparent @_optimize(none) @_semantics("constant_evaluable")
    public func emitEvent(_ name: StaticString, id: OSSignpostID = .exclusive, _ message: OSLogMessage) {
        osSignpostInternal(.event, logHandle, name, id, message, state: nil)
    }
    public func beginInterval(_ name: StaticString, id: OSSignpostID = .exclusive) -> OSSignpostIntervalState {
        _mosSignpost(.begin, nil, logHandle, name, id, "")
        return .beginState(id: id)
    }
    @_transparent @_optimize(none) @_semantics("constant_evaluable")
    public func beginInterval(_ name: StaticString, id: OSSignpostID = .exclusive, _ message: OSLogMessage) -> OSSignpostIntervalState {
        osSignpostInternal(.begin, logHandle, name, id, message, state: nil)
        return .beginState(id: id)
    }
    public func beginAnimationInterval(_ name: StaticString, id: OSSignpostID = .exclusive) -> OSSignpostIntervalState {
        _mosSignpost(.begin, nil, logHandle, name, id, "isAnimation=YES")
        return .beginState(id: id)
    }
    @_transparent @_optimize(none) @_semantics("constant_evaluable")
    public func beginAnimationInterval(_ name: StaticString, id: OSSignpostID = .exclusive,
                                       _ message: OSLogMessage) -> OSSignpostIntervalState {
        osSignpostAnimationInternal(logHandle, name, id, message)
        return .beginState(id: id)
    }
    public func endInterval(_ name: StaticString, _ state: OSSignpostIntervalState) {
        guard state._consume() else { return }
        _mosSignpost(.end, nil, logHandle, name, state.signpostID, "")
    }
    @_transparent @_optimize(none) @_semantics("constant_evaluable")
    public func endInterval(_ name: StaticString, _ state: OSSignpostIntervalState, _ message: OSLogMessage) {
        osSignpostInternal(.end, logHandle, name, state.signpostID, message, state: state)
    }
    public func withIntervalSignpost<T>(_ name: StaticString, id: OSSignpostID = .exclusive, around task: () throws -> T) rethrows -> T {
        let st = beginInterval(name, id: id)
        defer { endInterval(name, st) }
        return try task()
    }
    @_transparent @_optimize(none) @_semantics("constant_evaluable")
    public func withIntervalSignpost<T>(_ name: StaticString, id: OSSignpostID = .exclusive, _ message: OSLogMessage,
                                        around task: () throws -> T) rethrows -> T {
        let st = beginInterval(name, id: id, message)
        defer { endInterval(name, st) }
        return try task()
    }
}

// MARK: - OSAllocatedUnfairLock (macOS 13): o estado e o os_unfair_lock num ManagedBuffer, com o layout da Apple
// (@frozen, um campo de referência), porque os apps inlinam lock/unlock/withLock e só pedem o descritor do tipo

@_silgen_name("os_unfair_lock_lock") @usableFromInline internal func _mos_unfair_lock(_ l: UnsafeMutablePointer<os_unfair_lock>)
@_silgen_name("os_unfair_lock_unlock") @usableFromInline internal func _mos_unfair_unlock(_ l: UnsafeMutablePointer<os_unfair_lock>)
@_silgen_name("os_unfair_lock_trylock") @usableFromInline internal func _mos_unfair_trylock(_ l: UnsafeMutablePointer<os_unfair_lock>) -> Bool

@frozen
public struct OSAllocatedUnfairLock<State>: @unchecked Sendable {
    @usableFromInline let __lock: ManagedBuffer<State, os_unfair_lock>

    public init(uncheckedState initialState: State) {
        __lock = ManagedBuffer<State, os_unfair_lock>.create(minimumCapacity: 1) { b in
            b.withUnsafeMutablePointerToElements { $0.initialize(to: os_unfair_lock()) }
            return initialState
        }
    }
    public init(initialState: State) where State: Sendable { self.init(uncheckedState: initialState) }

    @inlinable
    public func withLockUnchecked<R>(_ body: (inout State) throws -> R) rethrows -> R {
        try __lock.withUnsafeMutablePointers { st, l in
            _mos_unfair_lock(l)
            defer { _mos_unfair_unlock(l) }
            return try body(&st.pointee)
        }
    }
    @inlinable
    public func withLock<R: Sendable>(_ body: @Sendable (inout State) throws -> R) rethrows -> R { try withLockUnchecked(body) }
    @inlinable
    public func withLockIfAvailableUnchecked<R>(_ body: (inout State) throws -> R) rethrows -> R? {
        try __lock.withUnsafeMutablePointers { st, l in
            guard _mos_unfair_trylock(l) else { return nil }
            defer { _mos_unfair_unlock(l) }
            return try body(&st.pointee)
        }
    }
    @inlinable
    public func withLockIfAvailable<R: Sendable>(_ body: @Sendable (inout State) throws -> R) rethrows -> R? { try withLockIfAvailableUnchecked(body) }
    @inlinable public func lock() { __lock.withUnsafeMutablePointerToElements { _mos_unfair_lock($0) } }
    @inlinable public func unlock() { __lock.withUnsafeMutablePointerToElements { _mos_unfair_unlock($0) } }
    @inlinable public func lockIfAvailable() -> Bool { __lock.withUnsafeMutablePointerToElements { _mos_unfair_trylock($0) } }

    /// para precondition(.owner) / precondition(.notOwner): a trava está (ou não) com a thread atual
    @frozen public enum Ownership: Hashable {
        case owner
        case notOwner
    }

    @inlinable
    public func precondition(_ condition: Ownership) {
        __lock.withUnsafeMutablePointerToElements { l in
            switch condition {
            case .owner: _mos_unfair_assert_owner(l)
            case .notOwner: _mos_unfair_assert_not_owner(l)
            }
        }
    }

    @inlinable
    public func withLockUnchecked<R>(flags: OSAllocatedUnfairLockFlags, _ body: (inout State) throws -> R) rethrows -> R {
        try __lock.withUnsafeMutablePointers { st, l in
            _mos_unfair_lock_with_flags(l, flags._translatedValue.rawValue)
            defer { _mos_unfair_unlock(l) }
            return try body(&st.pointee)
        }
    }
    @inlinable
    public func withLock<R: Sendable>(flags: OSAllocatedUnfairLockFlags, _ body: @Sendable (inout State) throws -> R) rethrows -> R {
        try withLockUnchecked(flags: flags, body)
    }
    @inlinable
    public func lock(flags: OSAllocatedUnfairLockFlags) {
        __lock.withUnsafeMutablePointerToElements { _mos_unfair_lock_with_flags($0, flags._translatedValue.rawValue) }
    }
}

@_silgen_name("os_unfair_lock_lock_with_flags") @usableFromInline
internal func _mos_unfair_lock_with_flags(_ l: UnsafeMutablePointer<os_unfair_lock>, _ flags: UInt32)
@_silgen_name("os_unfair_lock_assert_owner") @usableFromInline
internal func _mos_unfair_assert_owner(_ l: UnsafeMutablePointer<os_unfair_lock>)
@_silgen_name("os_unfair_lock_assert_not_owner") @usableFromInline
internal func _mos_unfair_assert_not_owner(_ l: UnsafeMutablePointer<os_unfair_lock>)

/// opções do OSAllocatedUnfairLock (macOS 15): adaptiveSpin vira OS_UNFAIR_LOCK_FLAG_ADAPTIVE_SPIN (0x40000)
public struct OSAllocatedUnfairLockFlags: OptionSet, Sendable {
    public let rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }
    public static let adaptiveSpin = OSAllocatedUnfairLockFlags(rawValue: 1 << 0)

    /// o os_unfair_lock_flags_t do C (OS_REFINED_FOR_SWIFT, por isso o __ no nome Swift)
    @usableFromInline internal var _translatedValue: __os_unfair_lock_flags_t {
        __os_unfair_lock_flags_t(rawValue: contains(.adaptiveSpin) ? 0x0004_0000 : 0)
    }
}

extension OSAllocatedUnfairLock where State == () {
    public init() { self.init(uncheckedState: ()) }
    @inlinable
    public func withLockUnchecked<R>(_ body: () throws -> R) rethrows -> R { try withLockUnchecked { (_: inout ()) in try body() } }
    @inlinable
    public func withLock<R: Sendable>(_ body: @Sendable () throws -> R) rethrows -> R { try withLockUnchecked(body) }
}
