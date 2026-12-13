// mOS — overlay Swift do Network.framework: NWProtocolFramer (protocolo de moldura escrito pelo app).
// No macOS o framer roda dentro da pilha do Network; aqui ele roda no Swift, por cima dos bytes da NWConnection do
// C: a entrada chega por nw_connection_receive e vai para o handleInput do app (parseInput/deliverInput), e cada
// send do app passa pelo handleOutput (parseOutput/writeOutput) antes de ir para o nw_connection_send. Tudo na fila
// da conexão, como no macOS. Só um framer por pilha (o primeiro das applicationProtocols); o
// prependApplicationProtocol não existe aqui (lança ENOTSUP).
import Darwin
import Dispatch
import Foundation

public protocol NWProtocolFramerImplementation: AnyObject {
    static var label: String { get }
    init(framer: NWProtocolFramer.Instance)
    func start(framer: NWProtocolFramer.Instance) -> NWProtocolFramer.StartResult
    func handleInput(framer: NWProtocolFramer.Instance) -> Int
    func handleOutput(framer: NWProtocolFramer.Instance, message: NWProtocolFramer.Message, messageLength: Int, isComplete: Bool)
    func wakeup(framer: NWProtocolFramer.Instance)
    func stop(framer: NWProtocolFramer.Instance) -> Bool
    func cleanup(framer: NWProtocolFramer.Instance)
}

public class NWProtocolFramer: NWProtocol {
    public class Definition: NWProtocolDefinition {
        internal let _impl: NWProtocolFramerImplementation.Type
        public init(implementation: any NWProtocolFramerImplementation.Type) {
            _impl = implementation
            super.init(_nw: nil, name: implementation.label)
        }
    }

    public class Options: NWProtocolOptions {
        internal let _definition: Definition
        internal var _values: [String: Any] = [:]
        public init(definition: Definition) {
            _definition = definition
            super.init(_nw: nil)
        }
        public subscript(key: String) -> Any? {
            get { _values[key] }
            set(value) { _values[key] = value }
        }
    }

    public class Message: NWProtocolMetadata {
        internal let _definition: Definition
        internal var _values: [String: Any] = [:]
        public init(definition: Definition) {
            _definition = definition
            super.init(_nw: nil)
        }
        public init(instance: Instance) {
            _definition = instance._options._definition
            super.init(_nw: nil)
        }
        public subscript(key: String) -> Any? {
            get { _values[key] }
            set(value) { _values[key] = value }
        }
    }

    public enum StartResult {
        case ready
        case willMarkReady
        public static func == (a: StartResult, b: StartResult) -> Bool {
            switch (a, b) {
            case (.ready, .ready), (.willMarkReady, .willMarkReady): return true
            default: return false
            }
        }
    }

    final public class Instance: CustomDebugStringConvertible, @unchecked Sendable {
        internal weak var _conn: NWConnection?
        internal let _options: Options
        internal let _queue: DispatchQueue
        internal var _impl: NWProtocolFramerImplementation?
        internal var _in: [UInt8] = []
        internal var _eof = false
        internal var _error: NWError?
        internal var _passIn = false
        internal var _passOut = false
        internal var _ready = false
        internal var _stopped = false
        internal var _wakeGen = 0
        // mensagens já moldadas, esperando um receive do app
        internal var _delivered: [(Data, Message, Bool)] = []
        internal var _receivers: [@Sendable (Data?, NWConnection.ContentContext?, Bool, NWError?) -> Void] = []
        // a mensagem que o handleOutput está tratando agora
        internal var _out: [UInt8] = []
        internal var _outPos = 0

        internal init(connection: NWConnection, options: Options, queue: DispatchQueue) {
            _conn = connection
            _options = options
            _queue = queue
        }

        final public var debugDescription: String { "framer \(_options._definition.name)" }

        // ------------------------------------------------ ciclo de vida

        /// a conexão do C ficou pronta: o framer começa (na fila da conexão)
        internal func _transportReady() {
            let impl = _options._definition._impl.init(framer: self)
            _impl = impl
            let r = impl.start(framer: self)
            if r == .ready { markReady() }
            _readMore()
        }

        internal func _stop() {
            guard !_stopped, let impl = _impl else { return }
            _stopped = true
            _ = impl.stop(framer: self)
            impl.cleanup(framer: self)
            _wakeGen += 1
            _flushReceivers()
        }

        final public func markReady() {
            guard !_ready else { return }
            _ready = true
            _conn?._set(.ready)
        }

        final public func markFailed(error: NWError?) {
            _error = error ?? .posix(.EPROTO)
            _conn?._set(.failed(_error!))
            _conn?.cancel()
        }

        // ------------------------------------------------ entrada

        internal func _readMore() {
            guard let c = _conn, !_eof, !_stopped else { return }
            c._rawReceive(1, 65536) { d, _, complete, err in
                if let d = d, !d.isEmpty { self._in.append(contentsOf: d) }
                if complete || err != nil {
                    self._eof = true
                    if self._error == nil { self._error = err }
                }
                self._pumpInput()
                if !self._eof { self._readMore() }
            }
        }

        internal func _pumpInput() {
            if _passIn {
                if !_in.isEmpty {
                    let d = Data(_in)
                    _in.removeAll()
                    _delivered.append((d, Message(instance: self), false))
                }
            } else if let impl = _impl {
                // o app costuma tratar tudo o que tem num laço; repete enquanto ele consome
                while true {
                    let before = _in.count
                    _ = impl.handleInput(framer: self)
                    if _passIn || _in.isEmpty || _in.count == before { break }
                }
                if _passIn { _pumpInput(); return }
            }
            _flushReceivers()
        }

        internal func _flushReceivers() {
            while !_receivers.isEmpty {
                if !_delivered.isEmpty {
                    let (d, m, complete) = _delivered.removeFirst()
                    let r = _receivers.removeFirst()
                    let ctx = NWConnection.ContentContext(identifier: _options._definition.name, metadata: [m])
                    r(d, ctx, complete, nil)
                } else if _eof || _stopped {
                    let r = _receivers.removeFirst()
                    r(nil, nil, true, _error)
                } else {
                    break
                }
            }
        }

        internal func _appReceive(_ r: @escaping @Sendable (Data?, NWConnection.ContentContext?, Bool, NWError?) -> Void) {
            _queue.async {
                self._receivers.append(r)
                self._flushReceivers()
            }
        }

        final public func parseInput(minimumIncompleteLength: Int, maximumLength: Int,
                                     parse: (_ buffer: UnsafeMutableRawBufferPointer?, _ isComplete: Bool) -> Int) -> Bool {
            let need = max(minimumIncompleteLength, 0)
            guard _in.count >= need, !(_in.isEmpty && need > 0) else { return false }
            let n = min(_in.count, max(maximumLength, 0))
            let used = _in.withUnsafeMutableBytes { b -> Int in
                let sub = UnsafeMutableRawBufferPointer(rebasing: b[0..<n])
                return parse(n == 0 ? nil : sub, _eof && n == _in.count)
            }
            let k = min(max(used, 0), n)
            if k > 0 { _in.removeFirst(k) }
            return true
        }

        final public func deliverInput(data: Data, message: Message, isComplete: Bool) {
            _delivered.append((data, message, isComplete))
        }

        final public func deliverInputNoCopy(length: Int, message: Message, isComplete: Bool) -> Bool {
            guard length >= 0, _in.count >= length else { return false }
            let d = Data(_in[0..<length])
            _in.removeFirst(length)
            _delivered.append((d, message, isComplete))
            return true
        }

        final public func passThroughInput() { _passIn = true }

        // ------------------------------------------------ saída

        internal func _appSend(_ content: Data?, _ ctx: NWConnection.ContentContext, _ isComplete: Bool,
                               _ completion: NWConnection.SendCompletion) {
            _queue.async {
                guard let c = self._conn else { return }
                if self._passOut || self._impl == nil {
                    c._rawSend(content, ctx, isComplete, completion)
                    return
                }
                let msg = (ctx.protocolMetadata(definition: self._options._definition) as? Message) ?? Message(instance: self)
                self._out = content.map { [UInt8]($0) } ?? []
                self._outPos = 0
                self._impl!.handleOutput(framer: self, message: msg, messageLength: self._out.count, isComplete: isComplete)
                // o que o app não consumiu passa direto se ele pediu passThroughOutput no meio
                if self._passOut && self._outPos < self._out.count {
                    c._rawSend(Data(self._out[self._outPos...]), .defaultMessage, true, .idempotent)
                }
                self._out = []
                self._outPos = 0
                if case .contentProcessed(let h) = completion { h(nil) }
            }
        }

        final public func parseOutput(minimumIncompleteLength: Int, maximumLength: Int,
                                      parse: (_ buffer: UnsafeMutableRawBufferPointer?, _ isComplete: Bool) -> Int) -> Bool {
            let left = _out.count - _outPos
            guard left >= max(minimumIncompleteLength, 0) else { return false }
            let n = min(left, max(maximumLength, 0))
            let used = _out.withUnsafeMutableBytes { b -> Int in
                let sub = UnsafeMutableRawBufferPointer(rebasing: b[_outPos..<(_outPos + n)])
                return parse(n == 0 ? nil : sub, n == left)
            }
            _outPos += min(max(used, 0), n)
            return true
        }

        final public func writeOutput(data: Data) {
            _conn?._rawSend(data, .defaultMessage, true, .idempotent)
        }

        @usableFromInline
        final internal func writeOutput(discontiguousData: DispatchData) {
            writeOutput(data: Data(discontiguousData))
        }

        final public func writeOutputNoCopy(length: Int) throws {
            guard length >= 0, _out.count - _outPos >= length else { throw NWError.posix(.EINVAL) }
            if length > 0 { writeOutput(data: Data(_out[_outPos..<(_outPos + length)])) }
            _outPos += length
        }

        final public func passThroughOutput() { _passOut = true }

        // ------------------------------------------------ tempo e fila

        public enum WakeupTime {
            case milliseconds(UInt64)
            case forever
        }

        final public func scheduleWakeup(wakeupTime: WakeupTime) {
            _wakeGen += 1
            guard case .milliseconds(let ms) = wakeupTime else { return }
            let gen = _wakeGen
            _queue.asyncAfter(deadline: .now() + .milliseconds(Int(clamping: ms))) {
                guard gen == self._wakeGen, !self._stopped, let impl = self._impl else { return }
                impl.wakeup(framer: self)
            }
        }

        final public func async(execute: @escaping () -> Void) { _queue.async(execute: execute) }

        final public var remote: NWEndpoint? { _conn?.endpoint }
        final public var local: NWEndpoint? { _conn?.currentPath?.localEndpoint }
        final public var parameters: NWParameters? { _conn?.parameters }
        final public var options: Options { _options }

        /// a pilha do C é montada antes da conexão começar: não dá para pôr um protocolo por cima depois
        final public func prependApplicationProtocol(options: NWProtocolOptions) throws {
            throw NWError.posix(.ENOTSUP)
        }
        final public func prependApplicationProtocolIgnoringReady(options: NWProtocolOptions) throws {
            throw NWError.posix(.ENOTSUP)
        }
    }
}

extension NWProtocolFramer.StartResult: Equatable {}
extension NWProtocolFramer.StartResult: Hashable {}
