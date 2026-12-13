// mOS — overlay Dispatch (fase 3): o resto da API do overlay da Apple que binários usam — DispatchSpecificKey e
// get/setSpecific, concurrentPerform, as fontes de pressão de memória e de arquivo, DispatchData e
// _dispatchPreconditionTest. Mesmos nomes e assinaturas da Apple.

@_silgen_name("dispatch_queue_set_specific")
internal func _mos_queue_set_specific(_ q: DispatchQueue, _ key: UnsafeRawPointer, _ ctx: UnsafeMutableRawPointer?,
                                      _ dtor: (@convention(c) (UnsafeMutableRawPointer?) -> Void)?)
@_silgen_name("dispatch_queue_get_specific")
internal func _mos_queue_get_specific(_ q: DispatchQueue, _ key: UnsafeRawPointer) -> UnsafeMutableRawPointer?
@_silgen_name("dispatch_get_specific")
internal func _mos_get_specific(_ key: UnsafeRawPointer) -> UnsafeMutableRawPointer?
@_silgen_name("dispatch_data_create")
internal func _mos_data_create(_ buf: UnsafeRawPointer?, _ n: Int, _ q: DispatchQueue?, _ destructor: UnsafeRawPointer?) -> __DispatchData
@_silgen_name("CFDataGetLength") internal func _mos_cfdata_len(_ d: __DispatchData) -> Int
@_silgen_name("CFDataGetBytePtr") internal func _mos_cfdata_bytes(_ d: __DispatchData) -> UnsafePointer<UInt8>?

// MARK: - valores por fila

public final class DispatchSpecificKey<T> {
    public init() {}
}

internal final class _DispatchSpecificValue<T> {
    internal let value: T
    internal init(value: T) { self.value = value }
}

private func _mosDestructSpecific(_ p: UnsafeMutableRawPointer?) {
    if let p { Unmanaged<AnyObject>.fromOpaque(p).release() }
}

extension DispatchQueue {
    public func setSpecific<T>(key: DispatchSpecificKey<T>, value: T?) {
        let k = UnsafeRawPointer(Unmanaged.passUnretained(key).toOpaque())
        let v = value.map { UnsafeMutableRawPointer(Unmanaged.passRetained(_DispatchSpecificValue(value: $0)).toOpaque()) }
        _mos_queue_set_specific(self, k, v, v == nil ? nil : { _mosDestructSpecific($0) })
    }

    public func getSpecific<T>(key: DispatchSpecificKey<T>) -> T? {
        let k = UnsafeRawPointer(Unmanaged.passUnretained(key).toOpaque())
        guard let p = _mos_queue_get_specific(self, k) else { return nil }
        return Unmanaged<_DispatchSpecificValue<T>>.fromOpaque(p).takeUnretainedValue().value
    }

    /// o valor da fila em que o código está rodando
    public class func getSpecific<T>(key: DispatchSpecificKey<T>) -> T? {
        let k = UnsafeRawPointer(Unmanaged.passUnretained(key).toOpaque())
        guard let p = _mos_get_specific(k) else { return nil }
        return Unmanaged<_DispatchSpecificValue<T>>.fromOpaque(p).takeUnretainedValue().value
    }

    /// o dispatch do mOS ainda não tem threads por fila: as iterações rodam em ordem na thread atual
    public class func concurrentPerform(iterations: Int, execute work: (Int) -> Void) {
        for i in 0..<max(iterations, 0) { work(i) }
    }
}

// MARK: - fontes de pressão de memória e de arquivo (o mOS ainda não as dispara)

extension DispatchSource {
    public struct MemoryPressureEvent: OptionSet, RawRepresentable {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let normal = MemoryPressureEvent(rawValue: 0x1)
        public static let warning = MemoryPressureEvent(rawValue: 0x2)
        public static let critical = MemoryPressureEvent(rawValue: 0x4)
        public static let all: MemoryPressureEvent = [.normal, .warning, .critical]
    }

    public struct FileSystemEvent: OptionSet, RawRepresentable {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let delete = FileSystemEvent(rawValue: 0x1)
        public static let write = FileSystemEvent(rawValue: 0x2)
        public static let extend = FileSystemEvent(rawValue: 0x4)
        public static let attrib = FileSystemEvent(rawValue: 0x8)
        public static let link = FileSystemEvent(rawValue: 0x10)
        public static let rename = FileSystemEvent(rawValue: 0x20)
        public static let revoke = FileSystemEvent(rawValue: 0x40)
        public static let funlock = FileSystemEvent(rawValue: 0x100)
        public static let all: FileSystemEvent = [.delete, .write, .extend, .attrib, .link, .rename, .revoke]
    }

    public static func makeMemoryPressureSource(eventMask: MemoryPressureEvent, queue: DispatchQueue? = nil) -> DispatchSourceMemoryPressure {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_memorypressure"), 0, eventMask.rawValue, queue),
                DispatchSourceMemoryPressure.self)
    }

    public static func makeFileSystemObjectSource(fileDescriptor: Int32, eventMask: FileSystemEvent,
                                                  queue: DispatchQueue? = nil) -> DispatchSourceFileSystemObject {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_vnode"), UInt(fileDescriptor), eventMask.rawValue, queue),
                DispatchSourceFileSystemObject.self)
    }
}

extension DispatchSourceMemoryPressure {
    public var data: DispatchSource.MemoryPressureEvent { DispatchSource.MemoryPressureEvent(rawValue: _mos_source_data(_mos_src(self))) }
    public var mask: DispatchSource.MemoryPressureEvent { DispatchSource.MemoryPressureEvent(rawValue: _mos_source_mask(_mos_src(self))) }
}

extension DispatchSourceFileSystemObject {
    public var handle: Int32 { Int32(truncatingIfNeeded: _mos_source_handle(_mos_src(self))) }
    public var data: DispatchSource.FileSystemEvent { DispatchSource.FileSystemEvent(rawValue: _mos_source_data(_mos_src(self))) }
    public var mask: DispatchSource.FileSystemEvent { DispatchSource.FileSystemEvent(rawValue: _mos_source_mask(_mos_src(self))) }
}

// MARK: - DispatchData (no mOS o dispatch_data_t é um NSData/CFData)

public struct DispatchData: RandomAccessCollection {
    public typealias Index = Int
    public typealias Element = UInt8
    public typealias Indices = Range<Int>

    internal var __wrapped: __DispatchData

    public static let empty = DispatchData(bytes: UnsafeRawBufferPointer(start: nil, count: 0))

    public init(bytes buffer: UnsafeRawBufferPointer) {
        __wrapped = _mos_data_create(buffer.baseAddress, buffer.count, nil, nil)
    }

    public init(bytes buffer: UnsafeBufferPointer<UInt8>) {
        self.init(bytes: UnsafeRawBufferPointer(buffer))
    }

    internal init(data: __DispatchData) { __wrapped = data }

    public var count: Int { _mos_cfdata_len(__wrapped) }
    public var startIndex: Int { 0 }
    public var endIndex: Int { count }
    public var indices: Range<Int> { 0..<count }
    public func index(after i: Int) -> Int { i + 1 }
    public func index(before i: Int) -> Int { i - 1 }

    public subscript(index: Int) -> UInt8 {
        precondition(index >= 0 && index < count, "DispatchData: índice fora")
        return _mos_cfdata_bytes(__wrapped)![index]
    }

    public func withUnsafeBytes<Result, ContentType>(body: (UnsafePointer<ContentType>) throws -> Result) rethrows -> Result {
        let p = _mos_cfdata_bytes(__wrapped) ?? UnsafePointer(bitPattern: 1)!
        return try UnsafeRawPointer(p).withMemoryRebound(to: ContentType.self, capacity: Swift.max(count, 1)) { try body($0) }
    }

    public func copyBytes(to pointer: UnsafeMutablePointer<UInt8>, count: Int) {
        guard count > 0, let p = _mos_cfdata_bytes(__wrapped) else { return }
        pointer.update(from: p, count: Swift.min(count, self.count))
    }

    public func copyBytes(to pointer: UnsafeMutableRawBufferPointer, count: Int) {
        guard let dst = pointer.baseAddress, count > 0, let p = _mos_cfdata_bytes(__wrapped) else { return }
        dst.copyMemory(from: p, byteCount: Swift.min(count, self.count, pointer.count))
    }

    public mutating func append(_ other: DispatchData) {
        var all = [UInt8](self)
        all.append(contentsOf: other)
        self = all.withUnsafeBytes { DispatchData(bytes: $0) }
    }

    public mutating func append(_ bytes: UnsafeRawBufferPointer) {
        var all = [UInt8](self)
        all.append(contentsOf: bytes)
        self = all.withUnsafeBytes { DispatchData(bytes: $0) }
    }

    public func subdata(in range: Range<Int>) -> DispatchData {
        let a = [UInt8](self)[range]
        return a.withUnsafeBytes { DispatchData(bytes: $0) }
    }
}

extension DispatchData {
    public typealias Iterator = DispatchDataIterator
    public func makeIterator() -> DispatchDataIterator { DispatchDataIterator(_data: self) }
}

/// Iterador de DispatchData, byte a byte (o dispatch_data_t do mOS tem uma região contígua)
public struct DispatchDataIterator: IteratorProtocol, Sequence {
    internal let _data: DispatchData
    internal var _position: Int = 0
    internal init(_data: DispatchData) { self._data = _data }
    public mutating func next() -> UInt8? {
        guard _position < _data.count else { return nil }
        defer { _position += 1 }
        return _data[_position]
    }
}

extension DispatchData: _ObjectiveCBridgeable {
    public func _bridgeToObjectiveC() -> __DispatchData { __wrapped }
    public static func _forceBridgeFromObjectiveC(_ input: __DispatchData, result: inout DispatchData?) {
        result = DispatchData(data: input)
    }
    public static func _conditionallyBridgeFromObjectiveC(_ input: __DispatchData, result: inout DispatchData?) -> Bool {
        result = DispatchData(data: input)
        return true
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: __DispatchData?) -> DispatchData {
        source.map { DispatchData(data: $0) } ?? .empty
    }
}

// MARK: - dispatchPrecondition: dispatch.c acompanha a fila de cada thread; a asserção falha abortando, como no macOS

@_silgen_name("dispatch_assert_queue") internal func _mos_assert_queue(_ q: DispatchQueue)
@_silgen_name("dispatch_assert_queue_barrier") internal func _mos_assert_queue_barrier(_ q: DispatchQueue)
@_silgen_name("dispatch_assert_queue_not") internal func _mos_assert_queue_not(_ q: DispatchQueue)

public func _dispatchPreconditionTest(_ condition: DispatchPredicate) -> Bool {
    switch condition {
    case .onQueue(let q): _mos_assert_queue(q)
    case .onQueueAsBarrier(let q): _mos_assert_queue_barrier(q)
    case .notOnQueue(let q): _mos_assert_queue_not(q)
    }
    return true
}

// MARK: - fontes de sinal e de processo (DISPATCH_SOURCE_TYPE_SIGNAL / _PROC)

extension DispatchSource {
    public struct ProcessEvent: OptionSet, RawRepresentable {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let exit = ProcessEvent(rawValue: 0x80000000)
        public static let fork = ProcessEvent(rawValue: 0x40000000)
        public static let exec = ProcessEvent(rawValue: 0x20000000)
        public static let signal = ProcessEvent(rawValue: 0x08000000)
        public static let all: ProcessEvent = [.exit, .fork, .exec, .signal]
    }

    public static func makeSignalSource(signal: Int32, queue: DispatchQueue? = nil) -> DispatchSourceSignal {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_signal"), UInt(signal), 0, queue), DispatchSourceSignal.self)
    }

    public static func makeProcessSource(identifier: pid_t, eventMask: ProcessEvent, queue: DispatchQueue? = nil) -> DispatchSourceProcess {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_proc"), UInt(identifier), eventMask.rawValue, queue),
                DispatchSourceProcess.self)
    }
}

extension DispatchSourceProcess {
    public var handle: pid_t { pid_t(truncatingIfNeeded: _mos_source_handle(_mos_src(self))) }
    public var data: DispatchSource.ProcessEvent { DispatchSource.ProcessEvent(rawValue: _mos_source_data(_mos_src(self))) }
    public var mask: DispatchSource.ProcessEvent { DispatchSource.ProcessEvent(rawValue: _mos_source_mask(_mos_src(self))) }
}

// MARK: - fontes Mach (DISPATCH_SOURCE_TYPE_MACH_SEND / _MACH_RECV, de dispatch_source.c do libSystem)

extension DispatchSource {
    public struct MachSendEvent: OptionSet, RawRepresentable {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let dead = MachSendEvent(rawValue: 0x1)   // DISPATCH_MACH_SEND_DEAD
    }

    public static func makeMachSendSource(port: mach_port_t, eventMask: MachSendEvent,
                                          queue: DispatchQueue? = nil) -> DispatchSourceMachSend {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_mach_send"), UInt(port), eventMask.rawValue, queue),
                DispatchSourceMachSend.self)
    }

    public static func makeMachReceiveSource(port: mach_port_t, queue: DispatchQueue? = nil) -> DispatchSourceMachReceive {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_mach_recv"), UInt(port), 0, queue),
                DispatchSourceMachReceive.self)
    }
}

extension DispatchSourceMachSend {
    public var handle: mach_port_t { mach_port_t(truncatingIfNeeded: _mos_source_handle(_mos_src(self))) }
    public var data: DispatchSource.MachSendEvent { DispatchSource.MachSendEvent(rawValue: _mos_source_data(_mos_src(self))) }
    public var mask: DispatchSource.MachSendEvent { DispatchSource.MachSendEvent(rawValue: _mos_source_mask(_mos_src(self))) }
}

extension DispatchSourceMachReceive {
    public var handle: mach_port_t { mach_port_t(truncatingIfNeeded: _mos_source_handle(_mos_src(self))) }
}

// MARK: - DispatchData.copyBytes(to:from:) (a forma genérica do overlay da Apple)

extension DispatchData {
    /// Copia os bytes de `range` (ou do início) para `buffer`, no máximo `buffer` inteiro; devolve quantos bytes foram.
    public func copyBytes<DestinationType>(to buffer: UnsafeMutableBufferPointer<DestinationType>, from range: Range<Int>? = nil) -> Int {
        let cap = buffer.count * MemoryLayout<DestinationType>.stride
        guard cap > 0, let dst = buffer.baseAddress else { return 0 }
        let r = range ?? 0..<count
        precondition(r.lowerBound >= 0 && r.upperBound <= count, "DispatchData.copyBytes: intervalo fora dos dados")
        let n = Swift.min(cap, r.count)
        guard n > 0, let p = _mos_cfdata_bytes(__wrapped) else { return 0 }
        UnsafeMutableRawPointer(dst).copyMemory(from: p + r.lowerBound, byteCount: n)
        return n
    }
}

// MARK: - DispatchIO (a API do IO.swift do swift-corelibs-libdispatch, Apache 2.0, sobre o dispatch_io do libSystem)

extension DispatchIO {
    public enum StreamType: UInt {
        case stream = 0
        case random = 1
    }

    public struct CloseFlags: OptionSet, RawRepresentable, Sendable {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public static let stop = CloseFlags(rawValue: 1)
    }

    public struct IntervalFlags: OptionSet, RawRepresentable, Sendable {
        public let rawValue: UInt
        public init(rawValue: UInt) { self.rawValue = rawValue }
        public init(nilLiteral: ()) { self.rawValue = 0 }
        public static let strictInterval = IntervalFlags(rawValue: 1)
    }

    public class func read(fromFileDescriptor: Int32, maxLength: Int, runningHandlerOn queue: DispatchQueue,
                           handler: @escaping (_ data: DispatchData, _ error: Int32) -> Void) {
        __dispatch_read(fromFileDescriptor, maxLength, queue) { (data: __DispatchData, error: Int32) in
            handler(DispatchData(data: data), error)
        }
    }

    public class func write(toFileDescriptor: Int32, data: DispatchData, runningHandlerOn queue: DispatchQueue,
                            handler: @escaping (_ data: DispatchData?, _ error: Int32) -> Void) {
        __dispatch_write(toFileDescriptor, data.__wrapped, queue) { (data: __DispatchData?, error: Int32) in
            handler(data.map { DispatchData(data: $0) }, error)
        }
    }

    public convenience init(type: StreamType, fileDescriptor: Int32, queue: DispatchQueue,
                            cleanupHandler: @escaping (_ error: Int32) -> Void) {
        self.init(__type: type.rawValue, fd: fileDescriptor, queue: queue, handler: cleanupHandler)
    }

    @available(swift, obsoleted: 4)
    public convenience init(type: StreamType, path: UnsafePointer<Int8>, oflag: Int32, mode: mode_t, queue: DispatchQueue,
                            cleanupHandler: @escaping (_ error: Int32) -> Void) {
        self.init(__type: type.rawValue, path: path, oflag: oflag, mode: mode, queue: queue, handler: cleanupHandler)
    }

    @available(swift, introduced: 4)
    public convenience init?(type: StreamType, path: UnsafePointer<Int8>, oflag: Int32, mode: mode_t, queue: DispatchQueue,
                             cleanupHandler: @escaping (_ error: Int32) -> Void) {
        self.init(__type: type.rawValue, path: path, oflag: oflag, mode: mode, queue: queue, handler: cleanupHandler)
    }

    public convenience init(type: StreamType, io: DispatchIO, queue: DispatchQueue,
                            cleanupHandler: @escaping (_ error: Int32) -> Void) {
        self.init(__type: type.rawValue, io: io, queue: queue, handler: cleanupHandler)
    }

    public func read(offset: off_t, length: Int, queue: DispatchQueue,
                     ioHandler: @escaping (_ done: Bool, _ data: DispatchData?, _ error: Int32) -> Void) {
        __dispatch_io_read(self, offset, length, queue) { (done: Bool, data: __DispatchData?, error: Int32) in
            ioHandler(done, data.map { DispatchData(data: $0) }, error)
        }
    }

    public func write(offset: off_t, data: DispatchData, queue: DispatchQueue,
                      ioHandler: @escaping (_ done: Bool, _ data: DispatchData?, _ error: Int32) -> Void) {
        __dispatch_io_write(self, offset, data.__wrapped, queue) { (done: Bool, data: __DispatchData?, error: Int32) in
            ioHandler(done, data.map { DispatchData(data: $0) }, error)
        }
    }

    public func setInterval(interval: DispatchTimeInterval, flags: IntervalFlags = []) {
        __dispatch_io_set_interval(self, UInt64(interval._nanoseconds), flags.rawValue)
    }

    public func close(flags: CloseFlags = []) {
        __dispatch_io_close(self, flags.rawValue)
    }
}
