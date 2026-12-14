// mOS — overlay Swift do Network.framework: NWProtocolFramer (protocolos de enquadramento escritos pelo app).
// O libSystem não tem o motor do nw_framer: nw_framer_create_definition/_create_options devolvem NULL
// (services_corpus.c), e nenhuma conexão do mOS passa os bytes por um framer. O que funciona aqui:
//  - Definition/Options/Message com os valores por chave (subscript), guardados no objeto Swift e, quando há objeto
//    C de mensagem, também nele (nw_framer_message_set_object_value);
//  - Instance como objeto de buffers: parseInput/deliverInput/writeOutput operam nos bytes que o próprio objeto
//    guarda. Nada no mOS cria uma Instance ligada a uma conexão; prependApplicationProtocol falha com ENOTSUP.
import Dispatch
import Foundation

public class NWProtocolFramer: NWProtocol {
    public class Definition: NWProtocolDefinition {
        internal let _implementation: any NWProtocolFramerImplementation.Type

        public init(implementation: any NWProtocolFramerImplementation.Type) {
            _implementation = implementation
            super.init(_nw: nil, name: implementation.label)
        }
    }

    public class Options: NWProtocolOptions {
        internal let _definition: NWProtocolFramer.Definition?
        internal var _values: [String: Any] = [:]
        internal let _lock = _NWLock()

        internal override init(_nw: nw_protocol_options_t?) {
            _definition = nil
            super.init(_nw: _nw)
        }

        public init(definition: NWProtocolFramer.Definition) {
            _definition = definition
            super.init(_nw: nil)
        }

        public subscript(key: String) -> Any? {
            get {
                if let v = _lock.sync({ _values[key] }) { return v }
                guard let o = _nw else { return nil }
                return nw_framer_options_copy_object_value(o, key)
            }
            set(value) {
                _lock.sync { _values[key] = value }
                if let o = _nw { nw_framer_options_set_object_value(o, key, value.map { $0 as AnyObject }) }
            }
        }
    }

    public class Message: NWProtocolMetadata {
        internal var _values: [String: Any] = [:]
        internal let _lock = _NWLock()

        internal override init(_nw: nw_protocol_metadata_t?) { super.init(_nw: _nw) }

        /// com definição do libSystem, a mensagem é um nw_protocol_metadata_t de framer; sem ela (o caso do mOS,
        /// em que a definição do app não vira objeto C), os valores ficam só no objeto Swift
        public init(definition: NWProtocolFramer.Definition) {
            super.init(_nw: definition._nw.flatMap { nw_framer_protocol_create_message($0) })
        }

        public init(instance: NWProtocolFramer.Instance) {
            super.init(_nw: instance._definition?._nw.flatMap { nw_framer_protocol_create_message($0) })
        }

        public subscript(key: String) -> Any? {
            get {
                if let v = _lock.sync({ _values[key] }) { return v }
                guard let m = _nw else { return nil }
                return nw_framer_message_copy_object_value(m, key)
            }
            set(value) {
                _lock.sync { _values[key] = value }
                if let m = _nw { nw_framer_message_set_object_value(m, key, value.map { $0 as AnyObject }) }
            }
        }
    }

    final public class Instance: CustomDebugStringConvertible, @unchecked Sendable {
        internal let _definition: NWProtocolFramer.Definition?
        internal let _options: NWProtocolFramer.Options
        internal let _queue = DispatchQueue(label: "mos.network.framer")
        internal let _lock = _NWLock()
        internal var _input: [UInt8] = []
        internal var _output: [UInt8] = []
        internal var _delivered: [(data: Data, message: NWProtocolFramer.Message, isComplete: Bool)] = []
        internal var _ready = false
        internal var _failure: NWError?
        internal var _passInput = false, _passOutput = false
        internal var _implementation: (any NWProtocolFramerImplementation)?

        internal init(options: NWProtocolFramer.Options) {
            _options = options
            _definition = options._definition
        }

        final public var debugDescription: String {
            "NWProtocolFramer.Instance(\(_definition?.name ?? "?"))"
        }

        final public func markReady() { _lock.sync { _ready = true } }
        final public func markFailed(error: NWError?) { _lock.sync { _failure = error ?? .posix(.ECONNABORTED) } }

        /// chama parse com até maximumLength bytes guardados; sem minimumIncompleteLength bytes, chama com nil e
        /// devolve false. O valor que parse devolve é o quanto ele consumiu
        final public func parseInput(minimumIncompleteLength: Int, maximumLength: Int,
                                     parse: (_ buffer: UnsafeMutableRawBufferPointer?, _ isComplete: Bool) -> Int) -> Bool {
            var buf = _lock.sync { _input }
            let n = min(buf.count, max(0, maximumLength))
            if n < minimumIncompleteLength || n == 0 {
                _ = parse(nil, false)
                return false
            }
            let used = buf.withUnsafeMutableBytes { raw -> Int in
                parse(UnsafeMutableRawBufferPointer(rebasing: raw[0..<n]), false)
            }
            let k = min(max(0, used), n)
            _lock.sync { _input.removeFirst(min(k, _input.count)) }
            return true
        }

        final public func deliverInput(data: Data, message: NWProtocolFramer.Message, isComplete: Bool) {
            _lock.sync { _delivered.append((data: data, message: message, isComplete: isComplete)) }
        }

        final public func deliverInputNoCopy(length: Int, message: NWProtocolFramer.Message, isComplete: Bool) -> Bool {
            _lock.sync {
                guard length >= 0, length <= _input.count else { return false }
                let d = Data(_input[0..<length])
                _input.removeFirst(length)
                _delivered.append((data: d, message: message, isComplete: isComplete))
                return true
            }
        }

        final public func passThroughInput() { _lock.sync { _passInput = true } }

        final public func parseOutput(minimumIncompleteLength: Int, maximumLength: Int,
                                      parse: (_ buffer: UnsafeMutableRawBufferPointer?, _ isComplete: Bool) -> Int) -> Bool {
            var buf = _lock.sync { _output }
            let n = min(buf.count, max(0, maximumLength))
            if n < minimumIncompleteLength || n == 0 {
                _ = parse(nil, false)
                return false
            }
            let used = buf.withUnsafeMutableBytes { raw -> Int in
                parse(UnsafeMutableRawBufferPointer(rebasing: raw[0..<n]), false)
            }
            let k = min(max(0, used), n)
            _lock.sync { _output.removeFirst(min(k, _output.count)) }
            return true
        }

        final public func writeOutput(data: Data) { _lock.sync { _output += [UInt8](data) } }

        @usableFromInline
        final internal func writeOutput(discontiguousData: DispatchData) { _lock.sync { _output += [UInt8](discontiguousData) } }

        @inlinable final public func writeOutput<Output>(data: Output) where Output: DataProtocol {
            if let dispatchData = data as? DispatchData {
                writeOutput(discontiguousData: dispatchData)
            } else if let data = data as? Data {
                writeOutput(data: data)
            } else {
                writeOutput(data: Data(data))
            }
        }

        /// manda direto para a saída os próximos `length` bytes de entrada
        final public func writeOutputNoCopy(length: Int) throws {
            try _lock.sync {
                guard length >= 0, length <= _input.count else { throw NWError.posix(.EINVAL) }
                _output += _input[0..<length]
                _input.removeFirst(length)
            }
        }

        final public func passThroughOutput() { _lock.sync { _passOutput = true } }

        public enum WakeupTime {
            case milliseconds(UInt64)
            case forever
        }

        final public func scheduleWakeup(wakeupTime: NWProtocolFramer.Instance.WakeupTime) {
            guard case .milliseconds(let ms) = wakeupTime else { return }
            _queue.asyncAfter(deadline: .now() + .milliseconds(Int(clamping: ms))) { [weak self] in
                guard let self, let impl = self._implementation else { return }
                impl.wakeup(framer: self)
            }
        }

        final public func async(execute: @escaping () -> Void) { _queue.async(execute: execute) }

        /// a Instance do mOS não está ligada a uma conexão: sem pontas nem parâmetros
        final public var remote: NWEndpoint? { nil }
        final public var local: NWEndpoint? { nil }
        final public var parameters: NWParameters? { nil }
        final public var options: NWProtocolFramer.Options { _options }

        final public func prependApplicationProtocol(options: NWProtocolOptions) throws { throw NWError.posix(.ENOTSUP) }
        final public func prependApplicationProtocolIgnoringReady(options: NWProtocolOptions) throws { throw NWError.posix(.ENOTSUP) }
    }

    public enum StartResult {
        case ready
        case willMarkReady

        public static func == (a: NWProtocolFramer.StartResult, b: NWProtocolFramer.StartResult) -> Bool {
            switch (a, b) {
            case (.ready, .ready), (.willMarkReady, .willMarkReady): return true
            default: return false
            }
        }
    }
}

extension NWProtocolFramer.StartResult: Equatable {}
extension NWProtocolFramer.StartResult: Hashable {}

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
