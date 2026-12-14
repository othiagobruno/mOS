// mOS — overlay Swift do Network.framework: NWProtocolFramer (protocolos de enquadramento escritos pelo app), por cima
// do nw_framer_* do libSystem (nwnet.c). Como no macOS, o framer Swift é o framer C: a Definition é um
// nw_framer_create_definition, as Options entram na pilha da conexão como qualquer protocolo de aplicação e o motor do
// nwnet.c roda o framer no fio da conexão, por cima do transporte (TCP/UDP; o TLS do mOS é do transporte, então fica
// por baixo). O start do C cria a Instance e a implementação do app; input, output, wakeup, stop e cleanup do C chamam
// os métodos dela. Os bytes que o app entrega (deliverInput) chegam ao receive da NWConnection com a Message no
// ContentContext. A pilha é montada antes do transporte começar: prependApplicationProtocol falha com ENOTSUP.
import Dispatch
import Foundation

public class NWProtocolFramer: NWProtocol {
    public class Definition: NWProtocolDefinition {
        internal let _implementation: any NWProtocolFramerImplementation.Type

        public init(implementation: any NWProtocolFramerImplementation.Type) {
            _implementation = implementation
            // o bloco de start fica com o tipo da implementação e uma referência fraca à definição: a definição C
            // (retida pelas opções e pelas conexões) não segura a Swift
            let box = _FramerDefinitionBox(implementation)
            let d = nw_framer_create_definition(implementation.label, 0) { f in
                NWProtocolFramer.Instance._start(f, box)
            }
            super.init(_nw: d, name: implementation.label)
            box.definition = self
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

        internal init(_nw: nw_protocol_options_t?, definition: NWProtocolFramer.Definition?) {
            _definition = definition
            super.init(_nw: _nw)
        }

        public init(definition: NWProtocolFramer.Definition) {
            _definition = definition
            super.init(_nw: definition._nw.flatMap { nw_framer_create_options($0) })
        }

        /// os valores ficam no objeto Swift e, como objeto, nas opções C: a Instance (que vê as opções pelo C) os lê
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

        public init(definition: NWProtocolFramer.Definition) {
            super.init(_nw: definition._nw.flatMap { nw_framer_protocol_create_message($0) })
        }

        public init(instance: NWProtocolFramer.Instance) {
            super.init(_nw: nw_framer_message_create(instance._nw))
        }

        /// os valores ficam também na mensagem C, para quem a recebe pelo ContentContext do outro lado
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

    /// o framer de uma conexão: um nw_framer_t do motor do nwnet.c. Os métodos valem dentro dos handlers (no fio da
    /// conexão) e dos blocos de async(execute:)
    final public class Instance: CustomDebugStringConvertible, @unchecked Sendable {
        internal let _nw: nw_framer_t
        internal let _definition: NWProtocolFramer.Definition?
        internal let _options: NWProtocolFramer.Options
        internal var _implementation: (any NWProtocolFramerImplementation)?

        internal init(_nw f: nw_framer_t, definition: NWProtocolFramer.Definition?) {
            _nw = f
            _definition = definition
            _options = NWProtocolFramer.Options(_nw: nw_framer_copy_options(f), definition: definition)
        }

        final public var debugDescription: String {
            "NWProtocolFramer.Instance(\(_definition?.name ?? "framer"))"
        }

        // ------------------------------------------------ ciclo de vida (chamado pelo motor do C)

        /// as Instances vivas, pelo nw_framer_t: os handlers C as acham aqui; o cleanup tira (e solta) a Instance
        nonisolated(unsafe) internal static var _live: [ObjectIdentifier: Instance] = [:]
        internal static let _liveLock = _NWLock()

        internal static func _start(_ f: nw_framer_t, _ box: _FramerDefinitionBox) -> Int32 {
            let inst = Instance(_nw: f, definition: box.definition)
            let key = ObjectIdentifier(f as AnyObject)
            _liveLock.sync { _live[key] = inst }
            let impl = box.implementation.init(framer: inst)
            inst._implementation = impl
            // o valor do handleInput é a dica de quantos bytes faltam; o motor chama de novo a cada leitura
            nw_framer_set_input_handler(f) { f in
                guard let i = Instance._find(f), let impl = i._implementation else { return 0 }
                return max(0, impl.handleInput(framer: i))
            }
            nw_framer_set_output_handler(f) { f, m, n, complete in
                guard let i = Instance._find(f), let impl = i._implementation else { return }
                impl.handleOutput(framer: i, message: NWProtocolFramer.Message(_nw: m), messageLength: n, isComplete: complete)
            }
            nw_framer_set_wakeup_handler(f) { f in
                guard let i = Instance._find(f) else { return }
                i._implementation?.wakeup(framer: i)
            }
            nw_framer_set_stop_handler(f) { f in
                guard let i = Instance._find(f) else { return true }
                return i._implementation?.stop(framer: i) ?? true
            }
            nw_framer_set_cleanup_handler(f) { f in
                let k = ObjectIdentifier(f as AnyObject)
                guard let i = Instance._liveLock.sync({ Instance._live.removeValue(forKey: k) }) else { return }
                i._implementation?.cleanup(framer: i)
                i._implementation = nil
            }
            // nw_framer_start_result_t: ready 1, will_mark_ready 2
            return impl.start(framer: inst) == .willMarkReady ? 2 : 1
        }

        internal static func _find(_ f: nw_framer_t) -> Instance? {
            let k = ObjectIdentifier(f as AnyObject)
            return _liveLock.sync { _live[k] }
        }

        final public func markReady() { nw_framer_mark_ready(_nw) }

        final public func markFailed(error: NWError?) {
            let code: Int32
            switch error {
            case .posix(let c)?: code = c.rawValue
            case .dns(let c)?, .tls(let c)?, .wifiAware(let c)?: code = c
            case nil: code = POSIXErrorCode.EPROTO.rawValue
            }
            nw_framer_mark_failed_with_error(_nw, code)
        }

        // ------------------------------------------------ entrada

        /// chama parse com até maximumLength bytes lidos do transporte e ainda não consumidos; sem
        /// minimumIncompleteLength bytes, devolve false sem chamar. O valor que parse devolve é o quanto ele consumiu
        final public func parseInput(minimumIncompleteLength: Int, maximumLength: Int,
                                     parse: (_ buffer: UnsafeMutableRawBufferPointer?, _ isComplete: Bool) -> Int) -> Bool {
            nw_framer_parse_input(_nw, max(0, minimumIncompleteLength), max(0, maximumLength), nil) { p, n, complete in
                let b = p.map { UnsafeMutableRawBufferPointer(start: $0, count: n) }
                return max(0, parse(b, complete))
            }
        }

        final public func deliverInput(data: Data, message: NWProtocolFramer.Message, isComplete: Bool) {
            guard let m = message._nw ?? nw_framer_message_create(_nw) else { return }
            data.withUnsafeBytes { raw in
                let p = raw.bindMemory(to: UInt8.self)
                var z: UInt8 = 0
                if let b = p.baseAddress { nw_framer_deliver_input(_nw, b, p.count, m, isComplete) }
                else { nw_framer_deliver_input(_nw, &z, 0, m, isComplete) }
            }
        }

        final public func deliverInputNoCopy(length: Int, message: NWProtocolFramer.Message, isComplete: Bool) -> Bool {
            guard length >= 0, let m = message._nw ?? nw_framer_message_create(_nw) else { return false }
            return nw_framer_deliver_input_no_copy(_nw, length, m, isComplete)
        }

        final public func passThroughInput() { nw_framer_pass_through_input(_nw) }

        // ------------------------------------------------ saída

        /// os bytes do send que o handleOutput está tratando
        final public func parseOutput(minimumIncompleteLength: Int, maximumLength: Int,
                                      parse: (_ buffer: UnsafeMutableRawBufferPointer?, _ isComplete: Bool) -> Int) -> Bool {
            nw_framer_parse_output(_nw, max(0, minimumIncompleteLength), max(0, maximumLength), nil) { p, n, complete in
                let b = p.map { UnsafeMutableRawBufferPointer(start: $0, count: n) }
                return max(0, parse(b, complete))
            }
        }

        final public func writeOutput(data: Data) {
            data.withUnsafeBytes { raw in
                let p = raw.bindMemory(to: UInt8.self)
                if let b = p.baseAddress, p.count > 0 { nw_framer_write_output(_nw, b, p.count) }
            }
        }

        @usableFromInline
        final internal func writeOutput(discontiguousData: DispatchData) { writeOutput(data: Data(discontiguousData)) }

        @inlinable final public func writeOutput<Output>(data: Output) where Output: DataProtocol {
            if let dispatchData = data as? DispatchData {
                writeOutput(discontiguousData: dispatchData)
            } else if let data = data as? Data {
                writeOutput(data: data)
            } else {
                writeOutput(data: Data(data))
            }
        }

        /// manda para o transporte, sem cópia, os próximos `length` bytes da mensagem que está saindo
        final public func writeOutputNoCopy(length: Int) throws {
            guard length >= 0, nw_framer_write_output_no_copy(_nw, length) else { throw NWError.posix(.EINVAL) }
        }

        final public func passThroughOutput() { nw_framer_pass_through_output(_nw) }

        // ------------------------------------------------ tempo e fila

        public enum WakeupTime {
            case milliseconds(UInt64)
            case forever
        }

        /// NW_FRAMER_WAKEUP_TIME_FOREVER é UINT64_MAX: tira o wakeup pendente
        final public func scheduleWakeup(wakeupTime: NWProtocolFramer.Instance.WakeupTime) {
            switch wakeupTime {
            case .milliseconds(let ms): nw_framer_schedule_wakeup(_nw, ms)
            case .forever: nw_framer_schedule_wakeup(_nw, UInt64.max)
            }
        }

        /// o bloco roda no fio da conexão, no próximo giro do motor
        final public func async(execute: @escaping () -> Void) { nw_framer_async(_nw, execute) }

        final public var remote: NWEndpoint? { nw_framer_copy_remote_endpoint(_nw).map { NWEndpoint(_nw: $0) } }
        final public var local: NWEndpoint? { nw_framer_copy_local_endpoint(_nw).map { NWEndpoint(_nw: $0) } }
        final public var parameters: NWParameters? { nw_framer_copy_parameters(_nw).map { NWParameters(_nw: $0) } }
        final public var options: NWProtocolFramer.Options { _options }

        final public func prependApplicationProtocol(options: NWProtocolOptions) throws {
            guard let o = options._nw, nw_framer_prepend_application_protocol(_nw, o) else { throw NWError.posix(.ENOTSUP) }
        }
        final public func prependApplicationProtocolIgnoringReady(options: NWProtocolOptions) throws {
            try prependApplicationProtocol(options: options)
        }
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

/// o que o bloco de start da definição C precisa: o tipo da implementação e (fraca) a Definition Swift
internal final class _FramerDefinitionBox: @unchecked Sendable {
    let implementation: any NWProtocolFramerImplementation.Type
    weak var definition: NWProtocolFramer.Definition?
    init(_ i: any NWProtocolFramerImplementation.Type) { implementation = i }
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
