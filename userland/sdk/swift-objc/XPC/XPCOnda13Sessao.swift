// mOS — o resto da API de sessões do XPC Swift sobre o XPCDictionary (XPCOnda13Objetos.swift): os inicializadores de
// XPCSession com handler de dicionário e por XPCEndpoint, o XPCListener.endpoint, o protocolo XPCPeerHandler, o
// XPCPeerRequirement por requisito de código leve, XPCReceivedMessage.handoffReply/senderSatisfies, o
// XPC_ERROR_PEER_CODE_SIGNING_REQUIREMENT e as funções C de sessão e de ouvinte com a forma Swift do SDK
// (xpc_session_*, xpc_listener_*, xpc_retain/xpc_release, xpc_session_create_flags_t), tudo sobre o xpc.c do
// libSystem do mOS. Os métodos que o SDK põe no corpo das classes (com entrada na vtable) estão em XPCSession.swift e
// só chamam os auxiliares daqui. O xpc_object_t aparece como AnyObject, com o nome mangled do SDK por @_silgen_name
// (veja o topo de XPCOnda13Objetos.swift).
//
// Fora: XPCReceivedMessage.isSync (o fio do xpc.c do mOS não distingue um envio síncrono de um assíncrono com
// resposta) e as entradas "initializing" (fc) dos inicializadores de conveniência, que este compilador não emite.

import Darwin
import Dispatch

// MARK: - API C do libSystem (xpc.c)

@_silgen_name("xpc_session_create_xpc_endpoint")
internal func _xpc13_session_create_xpc_endpoint(_ ep: _XO, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_listener_create_endpoint") internal func _xpc13_listener_create_endpoint(_ l: _XO) -> _XO?
@_silgen_name("xpc_peer_requirement_create_lwcr")
internal func _xpc13_peer_requirement_create_lwcr(_ d: _XO, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_peer_requirement_match_received_message")
internal func _xpc13_peer_requirement_match_received_message(_ r: _XO, _ m: _XO, _ err: UnsafeMutablePointer<_XO?>?) -> Bool
@_silgen_name("xpc_dictionary_handoff_reply")
internal func _xpc13_dictionary_handoff_reply(_ d: _XO, _ q: UnsafeMutableRawPointer?, _ b: @escaping @convention(block) () -> Void)

// MARK: - XPC_ERROR_PEER_CODE_SIGNING_REQUIREMENT (xpc/connection.h)

@_silgen_name("$s3XPC0A36_ERROR_PEER_CODE_SIGNING_REQUIREMENTSo13OS_xpc_object_pvg")
public func _mosXPCErrorPeerCodeSigningRequirement() -> AnyObject { _mos_xpc_static("_xpc_error_peer_code_signing_requirement") }

// MARK: - dicionários nas sessões

/// o bloco de mensagem de uma sessão com handler de dicionário: a resposta que o handler devolver vai pela conexão
internal func _xpc13_dict_message_block(_ handler: @escaping @Sendable (XPCDictionary) -> XPCDictionary?)
    -> @convention(block) (_XO?) -> Void {
    { m in
        guard let m = m else { return }
        let d = XPCDictionary(_retaining: m)
        if let r = handler(d) { d.reply(r) }
    }
}

extension XPCSession {
    internal func _xpc13_setDictHandler(_ h: @escaping @Sendable (XPCDictionary) -> XPCDictionary?) {
        _xpc_session_set_incoming_message_handler(_s, _xpc13_dict_message_block(h))
    }

    internal func _xpc13_send(message: XPCDictionary) throws {
        if let e = _xpc_session_send_message(_s, message._o) { throw XPCRichError(taking: e) }
    }

    internal func _xpc13_sendSync(message: XPCDictionary) throws -> XPCDictionary {
        var err: _XO? = nil
        guard let r = _xpc_session_send_message_with_reply_sync(_s, message._o, &err) else { throw XPCRichError(taking: err) }
        defer { _xpc_release(r) }
        // um erro de conexão (XPC_ERROR_CONNECTION_*) volta como dicionário de erro
        if _xpc13_is(r, XPC_TYPE_ERROR) || _xpc13_is(r, XPC_TYPE_RICH_ERROR) { throw XPCRichError(r) }
        return XPCDictionary(_retaining: r)
    }

    internal func _xpc13_send(message: XPCDictionary,
                              replyHandler: @escaping @Sendable (Result<XPCDictionary, XPCRichError>) -> Void) {
        _xpc_session_send_message_with_reply_async(_s, message._o) { reply, err in
            if let reply = reply, _xpc13_is(reply, XPC_TYPE_DICTIONARY) {
                replyHandler(.success(XPCDictionary(_retaining: reply)))
            } else {
                replyHandler(.failure(XPCRichError(err ?? reply)))
            }
        }
    }

    internal func _xpc13_finishDict(options: InitializationOptions, requirement: XPCPeerRequirement? = nil,
                                    incoming: (@Sendable (XPCDictionary) -> XPCDictionary?)?,
                                    cancellationHandler: (@Sendable (XPCRichError) -> Void)?) throws {
        if let h = incoming { _xpc13_setDictHandler(h) }
        try _finish(options: options, requirement: requirement, incoming: nil, cancellationHandler: cancellationHandler)
    }

    /// o nome do serviço que o endpoint leva: a sessão por endpoint é a sessão para esse serviço
    internal static func _xpc13_endpointName(_ endpoint: XPCEndpoint) throws -> String {
        guard let n = endpoint._name, !n.isEmpty else { throw XPCRichError(description: "Invalid endpoint") }
        return n
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension XPCSession {
    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            incomingMessageHandler: (@Sendable (XPCDictionary) -> XPCDictionary?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _xpc13_finishDict(options: options, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            incomingMessageHandler: (@Sendable (XPCDictionary) -> XPCDictionary?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _xpc13_finishDict(options: options, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }
}

@available(macOS 15.0, macCatalyst 18.0, *)
extension XPCSession {
    @preconcurrency
    public convenience init(endpoint: XPCEndpoint, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        let n = try XPCSession._xpc13_endpointName(endpoint)
        self.init(_taking: try XPCSession._create(machService: true, name: n, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: nil, cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init(endpoint: XPCEndpoint, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            incomingMessageHandler: (@Sendable (XPCDictionary) -> XPCDictionary?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        let n = try XPCSession._xpc13_endpointName(endpoint)
        self.init(_taking: try XPCSession._create(machService: true, name: n, targetQueue: targetQueue, options: options))
        try _xpc13_finishDict(options: options, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init<Message>(endpoint: XPCEndpoint, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                                     incomingMessageHandler: (@Sendable (Message) -> (any Encodable)?)? = nil,
                                     cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws where Message: Decodable {
        let n = try XPCSession._xpc13_endpointName(endpoint)
        self.init(_taking: try XPCSession._create(machService: true, name: n, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: incomingMessageHandler.map(_mos_xpc_decoding_handler),
                    cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init(endpoint: XPCEndpoint, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            incomingMessageHandler: (@Sendable (XPCReceivedMessage) -> (any Encodable)?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        let n = try XPCSession._xpc13_endpointName(endpoint)
        self.init(_taking: try XPCSession._create(machService: true, name: n, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }
}

@available(macOS 26.0, macCatalyst 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCSession {
    @preconcurrency
    public convenience init(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            requirement: XPCPeerRequirement,
                            incomingMessageHandler: (@Sendable (XPCDictionary) -> XPCDictionary?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _xpc13_finishDict(options: options, requirement: requirement, incoming: incomingMessageHandler,
                              cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init<Message>(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                                     requirement: XPCPeerRequirement,
                                     incomingMessageHandler: (@Sendable (Message) -> (any Encodable)?)? = nil,
                                     cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws where Message: Decodable {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _finish(options: options, requirement: requirement, incoming: incomingMessageHandler.map(_mos_xpc_decoding_handler),
                    cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            requirement: XPCPeerRequirement,
                            incomingMessageHandler: (@Sendable (XPCDictionary) -> XPCDictionary?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _xpc13_finishDict(options: options, requirement: requirement, incoming: incomingMessageHandler,
                              cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init<Message>(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                                     requirement: XPCPeerRequirement,
                                     incomingMessageHandler: (@Sendable (Message) -> (any Encodable)?)? = nil,
                                     cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws where Message: Decodable {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _finish(options: options, requirement: requirement, incoming: incomingMessageHandler.map(_mos_xpc_decoding_handler),
                    cancellationHandler: cancellationHandler)
    }
}

// MARK: - XPCListener: endpoint e o pedido de sessão com XPCPeerHandler

@available(macOS 15.0, macCatalyst 18.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCListener {
    /// o endpoint do ouvinte, para mandar numa mensagem e abrir uma sessão com XPCSession(endpoint:)
    public var endpoint: XPCEndpoint {
        guard let e = _xpc13_listener_create_endpoint(_ref.obj) else {
            fatalError("XPCListener.endpoint: o ouvinte não tem endpoint")
        }
        return XPCEndpoint(_taking: e)
    }
}

@available(macOS 14.0, macCatalyst 17.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
@preconcurrency
public protocol XPCPeerHandler: Sendable {
    associatedtype Input
    associatedtype Output
    func handleIncomingRequest(_: Input) -> Output?
    func handleCancellation(error: XPCRichError)
}

@available(macOS 14.0, macCatalyst 17.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension XPCPeerHandler {
    /// sem tratamento próprio, o cancelamento não faz nada
    public func handleCancellation(error: XPCRichError) {}
}

extension XPCListener.IncomingSessionRequest {
    internal func _xpc13_acceptDict(_ h: @escaping @Sendable (XPCDictionary) -> XPCDictionary?,
                                    _ c: (@Sendable (XPCRichError) -> Void)?) -> Decision {
        let p = _peer.obj
        _xpc_session_set_incoming_message_handler(p, _xpc13_dict_message_block(h))
        if let c = c { _xpc_session_set_cancel_handler(p, _mos_xpc_cancel_block(c)) }
        return Decision(_accepted: true, _reason: "")
    }

    /// a sessão do par entregue ao chamador antes de qualquer mensagem; o handler que ele devolver recebe as
    /// mensagens e o cancelamento
    internal func _xpc13_peerSession() -> XPCSession { XPCSession(_taking: _xpc_retain(_peer.obj)) }

    internal func _xpc13_acceptDictHandler<H: XPCPeerHandler>(_ make: (XPCSession) -> H) -> Decision
        where H.Input == XPCDictionary, H.Output == XPCDictionary {
        let h = make(_xpc13_peerSession())
        return _xpc13_acceptDict({ h.handleIncomingRequest($0) }, { h.handleCancellation(error: $0) })
    }

    internal func _xpc13_acceptMessageHandler<H: XPCPeerHandler>(_ make: (XPCSession) -> H) -> Decision
        where H.Input == XPCReceivedMessage, H.Output == any Encodable {
        let h = make(_xpc13_peerSession())
        let d: Decision = accept(incomingMessageHandler: { (m: XPCReceivedMessage) -> (any Encodable)? in h.handleIncomingRequest(m) },
                                 cancellationHandler: { h.handleCancellation(error: $0) })
        return d
    }

    internal func _xpc13_acceptDecodableHandler<H: XPCPeerHandler>(_ make: (XPCSession) -> H) -> Decision
        where H.Input: Decodable, H.Output == any Encodable {
        let h = make(_xpc13_peerSession())
        let d: Decision = accept(incomingMessageHandler: { (m: H.Input) -> (any Encodable)? in h.handleIncomingRequest(m) },
                                 cancellationHandler: { h.handleCancellation(error: $0) })
        return d
    }
}

// MARK: - XPCPeerRequirement e XPCReceivedMessage

@available(macOS 26.0, macCatalyst 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCPeerRequirement {
    /// requisito de código leve (LightweightCodeRequirements) dado como dicionário
    public init(lightweightCodeRequirements dictionary: XPCDictionary) {
        self.init(_xpc13_peer_requirement_create_lwcr(dictionary._o, nil))
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension XPCReceivedMessage {
    /// a resposta vai sair depois: o corpo roda na fila e responde com reply(_:); o handler de mensagens devolve o
    /// resultado daqui (nil), e a sessão não responde por ele
    @preconcurrency
    public func handoffReply(to queue: DispatchQueue, _ continuation: @escaping @Sendable () -> Void) -> (any Encodable)? {
        _xpc13_dictionary_handoff_reply(_msg.obj, _mos_queue_ptr(queue)) { continuation() }
        return nil
    }
}

@available(macOS 26.0, macCatalyst 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCReceivedMessage {
    /// o remetente desta mensagem cumpre o requisito
    public func senderSatisfies(_ requirement: XPCPeerRequirement) -> Bool {
        guard let r = requirement._ref?.obj else { return false }
        var err: _XO? = nil
        let ok = _xpc13_peer_requirement_match_received_message(r, _msg.obj, &err)
        if let e = err { _xpc_release(e) }
        return ok
    }
}

// MARK: - a API C de sessões e ouvintes na forma Swift do SDK (macOS 13; substituída por XPCSession/XPCListener)

public struct xpc_session_create_flags_t: OptionSet, @unchecked Sendable {
    public let rawValue: UInt64
    public init(rawValue: UInt64) { self.rawValue = rawValue }
    public static let none = xpc_session_create_flags_t([])
    /// XPC_SESSION_CREATE_INACTIVE
    public static let inactive = xpc_session_create_flags_t(rawValue: 1 << 0)
    /// XPC_SESSION_CREATE_MACH_PRIVILEGED
    public static let privileged = xpc_session_create_flags_t(rawValue: 1 << 1)
}

/// no SDK, sem membros (as opções do ouvinte estão em XPCListener.InitializationOptions)
public struct xpc_listener_create_flags_t {}

/// o objeto +1 devolvido pela API C, como referência do Swift
@inline(__always) internal func _xpc13_take(_ p: _XO?) -> AnyObject? { p.map { Unmanaged<AnyObject>.fromOpaque($0).takeRetainedValue() } }

/// o erro +1 da API C no ponteiro de saída do Swift (que o retém e o põe no autorelease)
internal func _xpc13_out(_ err: _XO?, _ out: AutoreleasingUnsafeMutablePointer<AnyObject?>?) {
    let e = _xpc13_take(err)
    if let out = out { out.pointee = e }
}

@_silgen_name("$s3XPC019xpc_session_create_B8_serviceySo03OS_B7_object_pSgSPys4Int8VG_So0F15_dispatch_queueCSgAA0b1_c1_D8_flags_tVSAyADGSgtF")
public func xpc_session_create_xpc_service(_ name: UnsafePointer<CChar>, _ target_queue: DispatchQueue?,
                                           _ flags: xpc_session_create_flags_t,
                                           _ error_out: AutoreleasingUnsafeMutablePointer<AnyObject?>?) -> AnyObject? {
    var err: _XO? = nil
    let s = _xpc_session_create_xpc_service(name, _mos_queue_ptr(target_queue), flags.rawValue, &err)
    _xpc13_out(err, error_out)
    return _xpc13_take(s)
}

@_silgen_name("$s3XPC31xpc_session_create_mach_serviceySo03OS_B7_object_pSgSPys4Int8VG_So0G15_dispatch_queueCSgAA0b1_c1_D8_flags_tVSAyADGSgtF")
public func xpc_session_create_mach_service(_ mach_service: UnsafePointer<CChar>, _ target_queue: DispatchQueue?,
                                            _ flags: xpc_session_create_flags_t,
                                            _ error_out: AutoreleasingUnsafeMutablePointer<AnyObject?>?) -> AnyObject? {
    var err: _XO? = nil
    let s = _xpc_session_create_mach_service(mach_service, _mos_queue_ptr(target_queue), flags.rawValue, &err)
    _xpc13_out(err, error_out)
    return _xpc13_take(s)
}

@_silgen_name("$s3XPC40xpc_session_set_incoming_message_handleryySo03OS_B7_object_p_ySoAC_pctF")
public func xpc_session_set_incoming_message_handler(_ session: AnyObject, _ handler: @escaping (AnyObject) -> Void) {
    _xpc_session_set_incoming_message_handler(_xpc13_ptr(session)) { m in if let m = m { handler(_xpc13_obj(m)) } }
}

@_silgen_name("$s3XPC30xpc_session_set_cancel_handleryySo03OS_B7_object_p_ySoAC_pctF")
public func xpc_session_set_cancel_handler(_ session: AnyObject, _ cancel_handler: @escaping (AnyObject) -> Void) {
    _xpc_session_set_cancel_handler(_xpc13_ptr(session)) { e in if let e = e { cancel_handler(_xpc13_obj(e)) } }
}

@_silgen_name("$s3XPC28xpc_session_set_target_queueyySo03OS_B7_object_p_So0g10_dispatch_F0CSgtF")
public func xpc_session_set_target_queue(_ session: AnyObject, _ target_queue: DispatchQueue?) {
    _xpc_session_set_target_queue(_xpc13_ptr(session), _mos_queue_ptr(target_queue))
}

@_silgen_name("$s3XPC20xpc_session_activateySbSo03OS_B7_object_p_SAySoAC_pSgGSgtF")
public func xpc_session_activate(_ session: AnyObject, _ error_out: AutoreleasingUnsafeMutablePointer<AnyObject?>?) -> Bool {
    var err: _XO? = nil
    let ok = _xpc_session_activate(_xpc13_ptr(session), &err)
    _xpc13_out(err, error_out)
    return ok
}

@_silgen_name("$s3XPC18xpc_session_cancelyySo03OS_B7_object_pF")
public func xpc_session_cancel(_ session: AnyObject) { _xpc_session_cancel(_xpc13_ptr(session)) }

@_silgen_name("$s3XPC24xpc_session_send_messageySo03OS_B7_object_pSgSoAC_p_SoAC_ptF")
public func xpc_session_send_message(_ session: AnyObject, _ message: AnyObject) -> AnyObject? {
    _xpc13_take(_xpc_session_send_message(_xpc13_ptr(session), _xpc13_ptr(message)))
}

@_silgen_name("$s3XPC40xpc_session_send_message_with_reply_syncySo03OS_B7_object_pSgSoAC_p_SoAC_pSAyADGSgtF")
public func xpc_session_send_message_with_reply_sync(_ session: AnyObject, _ message: AnyObject,
                                                     _ error_out: AutoreleasingUnsafeMutablePointer<AnyObject?>?) -> AnyObject? {
    var err: _XO? = nil
    let r = _xpc_session_send_message_with_reply_sync(_xpc13_ptr(session), _xpc13_ptr(message), &err)
    _xpc13_out(err, error_out)
    return _xpc13_take(r)
}

@_silgen_name("$s3XPC41xpc_session_send_message_with_reply_asyncyySo03OS_B7_object_p_SoAC_pySoAC_pSg_ADtctF")
public func xpc_session_send_message_with_reply_async(_ session: AnyObject, _ message: AnyObject,
                                                      _ reply_handler: @escaping (AnyObject?, AnyObject?) -> Void) {
    _xpc_session_send_message_with_reply_async(_xpc13_ptr(session), _xpc13_ptr(message)) { r, e in
        reply_handler(r.map(_xpc13_obj), e.map(_xpc13_obj))
    }
}

@_silgen_name("$s3XPC28xpc_session_copy_descriptionySpys4Int8VGSgSo03OS_B7_object_pF")
public func xpc_session_copy_description(_ session: AnyObject) -> UnsafeMutablePointer<CChar>? {
    _xpc_session_copy_description(_xpc13_ptr(session))
}

@_silgen_name("$s3XPC19xpc_listener_createySo03OS_b1_C0CSgSPys4Int8VG_So0E15_dispatch_queueCSgAA0b1_c1_D8_flags_tVySo0e1_B7_object_pcSAySoAN_pSgGSgtF")
public func xpc_listener_create(_ service: UnsafePointer<CChar>, _ target_queue: DispatchQueue?, _ flags: xpc_listener_create_flags_t,
                                _ incoming_session_handler: @escaping (AnyObject) -> Void,
                                _ error_out: AutoreleasingUnsafeMutablePointer<AnyObject?>?) -> AnyObject? {
    var err: _XO? = nil
    let l = _xpc_listener_create(service, _mos_queue_ptr(target_queue), 0, { p in
        if let p = p { incoming_session_handler(_xpc13_obj(p)) }
    }, &err)
    _xpc13_out(err, error_out)
    return _xpc13_take(l)
}

@_silgen_name("$s3XPC21xpc_listener_activateySbSo03OS_b1_C0C_SAySo0e1_B7_object_pSgGSgtF")
public func xpc_listener_activate(_ listener: AnyObject, _ error_out: AutoreleasingUnsafeMutablePointer<AnyObject?>?) -> Bool {
    var err: _XO? = nil
    let ok = _xpc_listener_activate(_xpc13_ptr(listener), &err)
    _xpc13_out(err, error_out)
    return ok
}

@_silgen_name("$s3XPC19xpc_listener_cancelyySo03OS_b1_C0CF")
public func xpc_listener_cancel(_ listener: AnyObject) { _xpc_listener_cancel(_xpc13_ptr(listener)) }

@_silgen_name("$s3XPC24xpc_listener_reject_peeryySo03OS_B7_object_p_SPys4Int8VGtF")
public func xpc_listener_reject_peer(_ peer: AnyObject, _ reason: UnsafePointer<CChar>) {
    _xpc_listener_reject_peer(_xpc13_ptr(peer), reason)
}

@_silgen_name("$s3XPC29xpc_listener_copy_descriptionySpys4Int8VGSgSo03OS_b1_C0CF")
public func xpc_listener_copy_description(_ listener: AnyObject) -> UnsafeMutablePointer<CChar>? {
    _xpc_listener_copy_description(_xpc13_ptr(listener))
}

/// a contagem manual do objeto (o ARC do Swift já conta: cada xpc_retain pede um xpc_release)
@_silgen_name("$s3XPC10xpc_retainySo03OS_B7_object_pSoAC_pF")
public func xpc_retain(_ object: AnyObject) -> AnyObject {
    _xpc_retain(_xpc13_ptr(object))
    return object
}

@_silgen_name("$s3XPC11xpc_releaseyySo03OS_B7_object_pF")
public func xpc_release(_ object: AnyObject) { _xpc_release(_xpc13_ptr(object)) }
