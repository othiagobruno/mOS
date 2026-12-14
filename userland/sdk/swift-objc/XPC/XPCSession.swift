// mOS — a API Swift de sessões do XPC (macOS 14+): XPCSession, XPCListener, XPCListener.IncomingSessionRequest,
// XPCReceivedMessage, XPCRichError e XPCPeerRequirement, com os nomes e as assinaturas do XPC.swiftinterface do SDK.
// Implementação própria sobre a API C de sessões do libSystem do mOS (userland/libsystem/xpc.c: xpc_session_*,
// xpc_listener_*, xpc_rich_error_*, xpc_peer_requirement_*), declarada aqui por @_silgen_name como o resto deste
// overlay (não há módulo C do XPC no include). Os objetos XPC são ponteiros crus, contados com xpc_retain/xpc_release;
// os handlers vão para o C como blocos (@convention(block)), que o xpc.c copia com _Block_copy: os parâmetros de bloco
// são @escaping, senão o Swift monta o bloco e o contexto na pilha e a cópia do C fica com o contexto solto.
//
// Mensagens Codable: o Encodable vira um xpc_dictionary pela codificação de XPCCoding.swift (contêiner com chaves ->
// dicionário, sem chaves -> array, inteiros -> int64/uint64, ponto flutuante -> double). Um valor de topo com chaves é
// o próprio dicionário da mensagem, então um par em C lê os campos pelo nome; outro valor de topo vai na chave "root".
// Esse formato é o do mOS: o do macOS não é documentado, e as duas pontas aqui usam este overlay.
//
// Fora (não implementado): as variantes com XPCDictionary (o tipo XPCDictionary não existe neste overlay), XPCEndpoint,
// XPCPeerHandler, XPCReceivedMessage.handoffReply/isSync/senderSatisfies, XPCSession(fromConnection:) e
// extractConnection() (pedem o tipo xpc_object_t, que este overlay não nomeia).

import Darwin
import Dispatch

// MARK: - API C do libSystem (xpc.c)

@usableFromInline internal typealias _XO = UnsafeMutableRawPointer

@_silgen_name("xpc_retain") @discardableResult internal func _xpc_retain(_ o: _XO) -> _XO
@_silgen_name("xpc_release") internal func _xpc_release(_ o: _XO)
@_silgen_name("free") internal func _mos_free(_ p: UnsafeMutableRawPointer?)

@_silgen_name("xpc_session_create_xpc_service")
internal func _xpc_session_create_xpc_service(_ name: UnsafePointer<CChar>, _ q: UnsafeMutableRawPointer?, _ flags: UInt64,
                                              _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_session_create_mach_service")
internal func _xpc_session_create_mach_service(_ name: UnsafePointer<CChar>, _ q: UnsafeMutableRawPointer?, _ flags: UInt64,
                                               _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_session_activate")
internal func _xpc_session_activate(_ s: _XO, _ err: UnsafeMutablePointer<_XO?>?) -> Bool
@_silgen_name("xpc_session_set_incoming_message_handler")
internal func _xpc_session_set_incoming_message_handler(_ s: _XO, _ h: (@convention(block) (_XO?) -> Void)?)
@_silgen_name("xpc_session_set_cancel_handler")
internal func _xpc_session_set_cancel_handler(_ s: _XO, _ h: (@convention(block) (_XO?) -> Void)?)
@_silgen_name("xpc_session_set_target_queue")
internal func _xpc_session_set_target_queue(_ s: _XO, _ q: UnsafeMutableRawPointer?)
@_silgen_name("xpc_session_cancel") internal func _xpc_session_cancel(_ s: _XO)
@_silgen_name("xpc_session_send_message") internal func _xpc_session_send_message(_ s: _XO, _ m: _XO) -> _XO?
@_silgen_name("xpc_session_send_message_with_reply_sync")
internal func _xpc_session_send_message_with_reply_sync(_ s: _XO, _ m: _XO, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_session_send_message_with_reply_async")
internal func _xpc_session_send_message_with_reply_async(_ s: _XO, _ m: _XO, _ h: @escaping @convention(block) (_XO?, _XO?) -> Void)
@_silgen_name("xpc_session_copy_description") internal func _xpc_session_copy_description(_ s: _XO) -> UnsafeMutablePointer<CChar>?
@_silgen_name("xpc_session_set_peer_requirement") internal func _xpc_session_set_peer_requirement(_ s: _XO, _ r: _XO)
@_silgen_name("xpc_session_set_target_user_session_uid") internal func _xpc_session_set_target_user_session_uid(_ s: _XO, _ uid: UInt32)
@_silgen_name("_xpc_session_get_peer_audit_token_4SWIFT")
internal func _xpc_session_get_peer_audit_token(_ s: _XO, _ tok: UnsafeMutableRawPointer)

@_silgen_name("xpc_listener_create")
internal func _xpc_listener_create(_ service: UnsafePointer<CChar>, _ q: UnsafeMutableRawPointer?, _ flags: UInt64,
                                   _ h: @escaping @convention(block) (_XO?) -> Void, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_listener_create_anonymous")
internal func _xpc_listener_create_anonymous(_ q: UnsafeMutableRawPointer?, _ flags: UInt64,
                                             _ h: @escaping @convention(block) (_XO?) -> Void, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_listener_activate")
internal func _xpc_listener_activate(_ l: _XO, _ err: UnsafeMutablePointer<_XO?>?) -> Bool
@_silgen_name("xpc_listener_cancel") internal func _xpc_listener_cancel(_ l: _XO)
@_silgen_name("xpc_listener_reject_peer") internal func _xpc_listener_reject_peer(_ peer: _XO, _ reason: UnsafePointer<CChar>)
@_silgen_name("xpc_listener_copy_description") internal func _xpc_listener_copy_description(_ l: _XO) -> UnsafeMutablePointer<CChar>?
@_silgen_name("xpc_listener_set_peer_requirement") internal func _xpc_listener_set_peer_requirement(_ l: _XO, _ r: _XO)

@_silgen_name("xpc_rich_error_copy_description") internal func _xpc_rich_error_copy_description(_ e: _XO) -> UnsafeMutablePointer<CChar>?
@_silgen_name("xpc_rich_error_can_retry") internal func _xpc_rich_error_can_retry(_ e: _XO) -> Bool

@_silgen_name("xpc_peer_requirement_create_team_identity")
internal func _xpc_peer_requirement_create_team_identity(_ ident: UnsafePointer<CChar>?, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_peer_requirement_create_platform_identity")
internal func _xpc_peer_requirement_create_platform_identity(_ ident: UnsafePointer<CChar>?, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_peer_requirement_create_entitlement_exists")
internal func _xpc_peer_requirement_create_entitlement_exists(_ ent: UnsafePointer<CChar>, _ err: UnsafeMutablePointer<_XO?>?) -> _XO?
@_silgen_name("xpc_peer_requirement_create_entitlement_matches_value")
internal func _xpc_peer_requirement_create_entitlement_matches_value(_ ent: UnsafePointer<CChar>, _ v: _XO,
                                                                     _ err: UnsafeMutablePointer<_XO?>?) -> _XO?

@_silgen_name("xpc_dictionary_create_reply") internal func _xpc_dictionary_create_reply(_ d: _XO) -> _XO?
@_silgen_name("xpc_dictionary_expects_reply") internal func _xpc_dictionary_expects_reply(_ d: _XO) -> Bool

/// texto de um char * de xpc_*_copy_description (que o chamador solta)
internal func _mos_xpc_take_string(_ p: UnsafeMutablePointer<CChar>?) -> String? {
    guard let p = p else { return nil }
    defer { _mos_free(p) }
    return String(cString: p)
}

/// o dispatch_queue_t por baixo de um DispatchQueue (OS_dispatch_queue, um objeto ObjC)
internal func _mos_queue_ptr(_ q: DispatchQueue?) -> UnsafeMutableRawPointer? {
    q.map { Unmanaged.passUnretained($0).toOpaque() }
}

/// dono de uma referência +1 a um objeto XPC
@usableFromInline internal final class _XPCRef: @unchecked Sendable {
    @usableFromInline let obj: _XO
    init(taking o: _XO) { obj = o }
    init(retaining o: _XO) { obj = _xpc_retain(o) }
    deinit { _xpc_release(obj) }
}

// MARK: - XPCRichError

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
public struct XPCRichError: Error, Sendable {
    internal let _description: String
    internal let _canRetry: Bool

    internal init(description: String, canRetry: Bool = false) {
        _description = description
        _canRetry = canRetry
    }

    /// de um xpc_rich_error_t (ou um erro de conexão) que o chamador ainda solta
    internal init(_ e: _XO?) {
        if let e = e {
            _description = _mos_xpc_take_string(_xpc_rich_error_copy_description(e)) ?? "XPC error"
            _canRetry = _xpc_rich_error_can_retry(e)
        } else {
            _description = "XPC error"
            _canRetry = false
        }
    }

    /// de um erro +1 devolvido pela API C: lê e solta
    internal init(taking e: _XO?) {
        self.init(e)
        if let e = e { _xpc_release(e) }
    }

    /// a operação pode dar certo de novo (a conexão foi interrompida, não invalidada)
    public var canRetry: Bool { _canRetry }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension XPCRichError: CustomDebugStringConvertible {
    public var debugDescription: String { "XPCRichError: \(_description)" + (_canRetry ? " (can retry)" : "") }
}

// MARK: - XPCPeerRequirement

@available(macOS 26.0, macCatalyst 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
public struct XPCPeerRequirement {
    internal let _ref: _XPCRef?

    internal init(_ o: _XO?) { _ref = o.map { _XPCRef(taking: $0) } }

    internal func _apply(_ body: (_XO) -> Void) { if let r = _ref { body(r.obj) } }
}

@available(macOS 26.0, macCatalyst 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCPeerRequirement {
    public static func hasEntitlement(_ entitlement: String) -> XPCPeerRequirement {
        XPCPeerRequirement(entitlement.withCString { _xpc_peer_requirement_create_entitlement_exists($0, nil) })
    }

    public static func entitlement(_ entitlement: String, matches value: Bool) -> XPCPeerRequirement {
        _matching(entitlement, _XPCValue.bool(value))
    }

    public static func entitlement(_ entitlement: String, matches value: String) -> XPCPeerRequirement {
        _matching(entitlement, _XPCValue.string(value))
    }

    public static func entitlement(_ entitlement: String, matches value: Int) -> XPCPeerRequirement {
        _matching(entitlement, _XPCValue.int(Int64(value)))
    }

    public static func isFromSameTeam(andMatchesSigningIdentifier: String? = nil) -> XPCPeerRequirement {
        XPCPeerRequirement(_withOptionalCString(andMatchesSigningIdentifier) { _xpc_peer_requirement_create_team_identity($0, nil) })
    }

    public static func isPlatformCode(andMatchesSigningIdentifier: String? = nil) -> XPCPeerRequirement {
        XPCPeerRequirement(_withOptionalCString(andMatchesSigningIdentifier) { _xpc_peer_requirement_create_platform_identity($0, nil) })
    }

    internal static func _matching(_ entitlement: String, _ v: _XPCValue) -> XPCPeerRequirement {
        guard let o = v._makeXPC() else { return XPCPeerRequirement(nil) }
        defer { _xpc_release(o) }
        return XPCPeerRequirement(entitlement.withCString { _xpc_peer_requirement_create_entitlement_matches_value($0, o, nil) })
    }
}

@available(macOS 26.0, macCatalyst 26.0, *)
extension XPCPeerRequirement: Sendable {}

internal func _withOptionalCString<R>(_ s: String?, _ body: (UnsafePointer<CChar>?) -> R) -> R {
    if let s = s { return s.withCString { body($0) } }
    return body(nil)
}

// MARK: - XPCReceivedMessage

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
public struct XPCReceivedMessage {
    internal let _msg: _XPCRef
    /// a sessão por onde a resposta sai (nil numa resposta recebida: ela não espera outra)
    internal let _session: _XPCRef?

    internal init(message: _XO, session: _XO?) {
        _msg = _XPCRef(retaining: message)
        _session = session.map { _XPCRef(retaining: $0) }
    }

    /// o conteúdo da mensagem como T (a codificação de XPCCoding.swift)
    public func decode<T>(as type: T.Type = T.self) throws -> T where T: Decodable {
        try _XPCDecoding.decode(T.self, from: _msg.obj)
    }

    /// responde a uma mensagem que pede resposta; sem pedido de resposta, não faz nada (como no macOS)
    public func reply<Message>(_ object: Message) where Message: Encodable {
        _sendReply(object)
    }

    /// o remetente usou um envio com resposta
    public var expectsReply: Bool { _xpc_dictionary_expects_reply(_msg.obj) }

    internal func _sendReply(_ object: any Encodable) {
        guard let s = _session?.obj, _xpc_dictionary_expects_reply(_msg.obj),
              let reply = _xpc_dictionary_create_reply(_msg.obj) else { return }
        defer { _xpc_release(reply) }
        guard (try? _XPCEncoding.encode(object, into: reply)) != nil else { return }
        if let e = _xpc_session_send_message(s, reply) { _xpc_release(e) }
    }
}

/// o bloco de mensagem de uma sessão: entrega a XPCReceivedMessage e manda a resposta que o handler devolver
internal func _mos_xpc_message_block(_ session: _XO,
                                     _ handler: @escaping @Sendable (XPCReceivedMessage) -> (any Encodable)?)
    -> @convention(block) (_XO?) -> Void {
    let s = UInt(bitPattern: session)   // sem referência: o bloco vive dentro da própria sessão
    return { m in
        guard let m = m, let sp = UnsafeMutableRawPointer(bitPattern: s) else { return }
        let msg = XPCReceivedMessage(message: m, session: sp)
        if let r = handler(msg) { msg._sendReply(r) }
    }
}

internal func _mos_xpc_cancel_block(_ handler: @escaping @Sendable (XPCRichError) -> Void) -> @convention(block) (_XO?) -> Void {
    { e in handler(XPCRichError(e)) }
}

// MARK: - XPCSession

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
public class XPCSession {
    public struct InitializationOptions: OptionSet, Sendable {
        public let rawValue: UInt64
        public init(rawValue: UInt64) { self.rawValue = rawValue }
        public static let none = InitializationOptions([])
        /// a sessão nasce inativa: os handlers ficam prontos antes do activate()
        public static let inactive = InitializationOptions(rawValue: 1 << 0)
        /// serviço Mach no domínio do sistema (no mOS o mesmo bootstrap)
        public static let privileged = InitializationOptions(rawValue: 1 << 1)
    }

    internal let _ref: _XPCRef
    internal var _s: _XO { _ref.obj }

    internal init(_taking s: _XO) { _ref = _XPCRef(taking: s) }

    /// cria inativa, instala os handlers e ativa se as opções não pedirem .inactive
    internal static func _create(machService: Bool, name: String, targetQueue: DispatchQueue?,
                                 options: InitializationOptions) throws -> _XO {
        var err: _XO? = nil
        let flags = options.union(.inactive).rawValue
        let s = name.withCString { n in
            machService ? _xpc_session_create_mach_service(n, _mos_queue_ptr(targetQueue), flags, &err)
                        : _xpc_session_create_xpc_service(n, _mos_queue_ptr(targetQueue), flags, &err)
        }
        guard let s = s else { throw XPCRichError(taking: err) }
        return s
    }

    internal func _finish(options: InitializationOptions, requirement: XPCPeerRequirement? = nil,
                          incoming: (@Sendable (XPCReceivedMessage) -> (any Encodable)?)?,
                          cancellationHandler: (@Sendable (XPCRichError) -> Void)?) throws {
        if let h = incoming { _xpc_session_set_incoming_message_handler(_s, _mos_xpc_message_block(_s, h)) }
        if let h = cancellationHandler { _xpc_session_set_cancel_handler(_s, _mos_xpc_cancel_block(h)) }
        requirement?._apply { _xpc_session_set_peer_requirement(_s, $0) }
        if !options.contains(.inactive) { try activate() }
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: nil, cancellationHandler: cancellationHandler)
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init<Message>(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                                     incomingMessageHandler: (@Sendable (Message) -> (any Encodable)?)? = nil,
                                     cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws where Message: Decodable {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: incomingMessageHandler.map(_mos_xpc_decoding_handler),
                    cancellationHandler: cancellationHandler)
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            incomingMessageHandler: (@Sendable (XPCReceivedMessage) -> (any Encodable)?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: nil, cancellationHandler: cancellationHandler)
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init<Message>(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                                     incomingMessageHandler: (@Sendable (Message) -> (any Encodable)?)? = nil,
                                     cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws where Message: Decodable {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: incomingMessageHandler.map(_mos_xpc_decoding_handler),
                    cancellationHandler: cancellationHandler)
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public convenience init(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            incomingMessageHandler: (@Sendable (XPCReceivedMessage) -> (any Encodable)?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _finish(options: options, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public func setIncomingMessageHandler<Message>(_ incomingMessageHandler: @escaping @Sendable (Message) -> (any Encodable)?)
        where Message: Decodable {
        _xpc_session_set_incoming_message_handler(_s, _mos_xpc_message_block(_s, _mos_xpc_decoding_handler(incomingMessageHandler)))
    }

    @preconcurrency
    public func setIncomingMessageHandler(_ incomingMessageHandler: @escaping @Sendable (XPCReceivedMessage) -> (any Encodable)?) {
        _xpc_session_set_incoming_message_handler(_s, _mos_xpc_message_block(_s, incomingMessageHandler))
    }

    @preconcurrency
    public func setCancellationHandler(_ cancellationHandler: @escaping @Sendable (XPCRichError) -> Void) {
        _xpc_session_set_cancel_handler(_s, _mos_xpc_cancel_block(cancellationHandler))
    }

    public func setTargetQueue(_ targetQueue: DispatchQueue) {
        _xpc_session_set_target_queue(_s, _mos_queue_ptr(targetQueue))
    }

    public func activate() throws {
        var err: _XO? = nil
        if !_xpc_session_activate(_s, &err) { throw XPCRichError(taking: err) }
    }

    /// recusa o par (só vale numa sessão par, dentro do incomingSessionHandler do ouvinte)
    public func rejectPeer(reason: String) {
        reason.withCString { _xpc_listener_reject_peer(_s, $0) }
    }

    /// cancela a sessão; a razão é só diagnóstico (a API C não a leva adiante)
    public func cancel(reason: String) {
        _xpc_session_cancel(_s)
    }

    public func send<Message>(_ message: Message) throws where Message: Encodable {
        let m = try _XPCEncoding.makeMessage(message)
        defer { _xpc_release(m) }
        if let e = _xpc_session_send_message(_s, m) { throw XPCRichError(taking: e) }
    }

    public func sendSync<Message>(_ message: Message) throws -> XPCReceivedMessage where Message: Encodable {
        let m = try _XPCEncoding.makeMessage(message)
        defer { _xpc_release(m) }
        var err: _XO? = nil
        guard let r = _xpc_session_send_message_with_reply_sync(_s, m, &err) else { throw XPCRichError(taking: err) }
        defer { _xpc_release(r) }
        return XPCReceivedMessage(message: r, session: nil)
    }

    public func sendSync<Message, Reply>(_ message: Message) throws -> Reply where Message: Encodable, Reply: Decodable {
        try sendSync(message).decode(as: Reply.self)
    }

    @preconcurrency
    public func send<Message>(_ message: Message,
                              replyHandler: @escaping @Sendable (Result<XPCReceivedMessage, XPCRichError>) -> Void) throws
        where Message: Encodable {
        let m = try _XPCEncoding.makeMessage(message)
        defer { _xpc_release(m) }
        _xpc_session_send_message_with_reply_async(_s, m) { reply, err in
            if let reply = reply {
                replyHandler(.success(XPCReceivedMessage(message: reply, session: nil)))
            } else {
                replyHandler(.failure(XPCRichError(err)))
            }
        }
    }

    @preconcurrency
    public func send<Message, Reply>(_ message: Message,
                                     replyHandler: @escaping @Sendable (Result<Reply, any Error>) -> Void) throws
        where Message: Encodable, Reply: Decodable {
        try send(message) { (r: Result<XPCReceivedMessage, XPCRichError>) in
            switch r {
            case .success(let msg): replyHandler(Result { try msg.decode(as: Reply.self) })
            case .failure(let e): replyHandler(.failure(e))
            }
        }
    }

    // as variantes com XPCDictionary (entradas da vtable, como no SDK); o corpo está em XPCOnda13Sessao.swift
    @preconcurrency
    public func setIncomingMessageHandler(_ incomingMessageHandler: @escaping @Sendable (XPCDictionary) -> XPCDictionary?) {
        _xpc13_setDictHandler(incomingMessageHandler)
    }

    public func send(message: XPCDictionary) throws { try _xpc13_send(message: message) }

    public func sendSync(message: XPCDictionary) throws -> XPCDictionary { try _xpc13_sendSync(message: message) }

    @preconcurrency
    public func send(message: XPCDictionary, replyHandler: @escaping @Sendable (Result<XPCDictionary, XPCRichError>) -> Void) {
        _xpc13_send(message: message, replyHandler: replyHandler)
    }

    deinit {}
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension XPCSession {
    /// o audit token do outro lado (o pid vai no val[5]); zerado se a sessão não tem par
    public var auditToken: audit_token_t {
        var t = audit_token_t()
        withUnsafeMutableBytes(of: &t) { _xpc_session_get_peer_audit_token(_s, $0.baseAddress!) }
        return t
    }

    public func setTargetUserSession(userIdentifier: UInt32) {
        _xpc_session_set_target_user_session_uid(_s, userIdentifier)
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension XPCSession: CustomDebugStringConvertible {
    public var debugDescription: String { _mos_xpc_take_string(_xpc_session_copy_description(_s)) ?? "<XPCSession>" }
}

@available(macOS 26.0, macCatalyst 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCSession {
    public func setPeerRequirement(_ requirement: XPCPeerRequirement) {
        requirement._apply { _xpc_session_set_peer_requirement(_s, $0) }
    }

    @preconcurrency
    public convenience init(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            requirement: XPCPeerRequirement, cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _finish(options: options, requirement: requirement, incoming: nil, cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init(xpcService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            requirement: XPCPeerRequirement,
                            incomingMessageHandler: (@Sendable (XPCReceivedMessage) -> (any Encodable)?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: false, name: xpcService, targetQueue: targetQueue, options: options))
        try _finish(options: options, requirement: requirement, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            requirement: XPCPeerRequirement, cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _finish(options: options, requirement: requirement, incoming: nil, cancellationHandler: cancellationHandler)
    }

    @preconcurrency
    public convenience init(machService: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            requirement: XPCPeerRequirement,
                            incomingMessageHandler: (@Sendable (XPCReceivedMessage) -> (any Encodable)?)? = nil,
                            cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) throws {
        self.init(_taking: try XPCSession._create(machService: true, name: machService, targetQueue: targetQueue, options: options))
        try _finish(options: options, requirement: requirement, incoming: incomingMessageHandler, cancellationHandler: cancellationHandler)
    }
}

/// handler de mensagem tipada: decodifica como Message; mensagem que não decodifica fica sem resposta
internal func _mos_xpc_decoding_handler<Message: Decodable>(_ h: @escaping @Sendable (Message) -> (any Encodable)?)
    -> @Sendable (XPCReceivedMessage) -> (any Encodable)? {
    { msg in
        guard let m = try? msg.decode(as: Message.self) else { return nil }
        return h(m)
    }
}

// MARK: - XPCListener

@available(macOS 14.0, macCatalyst 17.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
public class XPCListener {
    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public struct InitializationOptions: OptionSet, Sendable {
        public let rawValue: UInt64
        public init(rawValue: UInt64) { self.rawValue = rawValue }
        public static let none = InitializationOptions([])
        public static let inactive = InitializationOptions(rawValue: 1 << 0)
    }

    /// um cliente novo, entregue ao incomingSessionHandler antes de qualquer mensagem dele
    public class IncomingSessionRequest {
        public struct Decision {
            internal let _accepted: Bool
            internal let _reason: String
        }

        internal let _peer: _XPCRef
        internal init(peer: _XO) { _peer = _XPCRef(retaining: peer) }

        @preconcurrency
        public func accept<Message>(incomingMessageHandler: @escaping @Sendable (Message) -> (any Encodable)?,
                                    cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) -> Decision
            where Message: Decodable {
            accept(incomingMessageHandler: _mos_xpc_decoding_handler(incomingMessageHandler), cancellationHandler: cancellationHandler)
        }

        @preconcurrency
        public func accept(incomingMessageHandler: @escaping @Sendable (XPCReceivedMessage) -> (any Encodable)?,
                           cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) -> Decision {
            let p = _peer.obj
            _xpc_session_set_incoming_message_handler(p, _mos_xpc_message_block(p, incomingMessageHandler))
            if let h = cancellationHandler { _xpc_session_set_cancel_handler(p, _mos_xpc_cancel_block(h)) }
            return Decision(_accepted: true, _reason: "")
        }

        @preconcurrency
        public func accept<Message>(incomingMessageHandler: @escaping @Sendable (Message) -> (any Encodable)?,
                                    cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) -> (Decision, XPCSession)
            where Message: Decodable {
            let d: Decision = accept(incomingMessageHandler: incomingMessageHandler, cancellationHandler: cancellationHandler)
            return (d, XPCSession(_taking: _xpc_retain(_peer.obj)))
        }

        @preconcurrency
        public func accept(incomingMessageHandler: @escaping @Sendable (XPCReceivedMessage) -> (any Encodable)?,
                           cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) -> (Decision, XPCSession) {
            let d: Decision = accept(incomingMessageHandler: incomingMessageHandler, cancellationHandler: cancellationHandler)
            return (d, XPCSession(_taking: _xpc_retain(_peer.obj)))
        }

        // as variantes com XPCDictionary e com XPCPeerHandler (entradas da vtable, como no SDK); o corpo está em
        // XPCOnda13Sessao.swift
        @preconcurrency
        public func accept(incomingMessageHandler: @escaping @Sendable (XPCDictionary) -> XPCDictionary?,
                           cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) -> Decision {
            _xpc13_acceptDict(incomingMessageHandler, cancellationHandler)
        }

        @preconcurrency
        public func accept(incomingMessageHandler: @escaping @Sendable (XPCDictionary) -> XPCDictionary?,
                           cancellationHandler: (@Sendable (XPCRichError) -> Void)? = nil) -> (Decision, XPCSession) {
            (_xpc13_acceptDict(incomingMessageHandler, cancellationHandler), _xpc13_peerSession())
        }

        public func accept<Handler>(_ inactiveSessionHandler: (XPCSession) -> Handler) -> Decision
            where Handler: XPCPeerHandler, Handler.Input == XPCDictionary, Handler.Output == XPCDictionary {
            _xpc13_acceptDictHandler(inactiveSessionHandler)
        }

        public func accept<Handler>(_ inactiveSessionHandler: (XPCSession) -> Handler) -> Decision
            where Handler: XPCPeerHandler, Handler.Input: Decodable, Handler.Output == any Encodable {
            _xpc13_acceptDecodableHandler(inactiveSessionHandler)
        }

        public func accept<Handler>(_ inactiveSessionHandler: (XPCSession) -> Handler) -> Decision
            where Handler: XPCPeerHandler, Handler.Input == XPCReceivedMessage, Handler.Output == any Encodable {
            _xpc13_acceptMessageHandler(inactiveSessionHandler)
        }

        public func reject(reason: String) -> Decision {
            Decision(_accepted: false, _reason: reason)
        }

        deinit {}
    }

    internal let _ref: _XPCRef

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public init(service: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                incomingSessionHandler: @escaping @Sendable (IncomingSessionRequest) -> IncomingSessionRequest.Decision) throws {
        let block = XPCListener._sessionBlock(incomingSessionHandler)
        var err: _XO? = nil
        let l = service.withCString { _xpc_listener_create($0, _mos_queue_ptr(targetQueue), options.rawValue, block, &err) }
        guard let l = l else { throw XPCRichError(taking: err) }
        _ref = _XPCRef(taking: l)
    }

    /// ouvinte anônimo: um nome único deste processo no bootstrap (xpc_listener_create_anonymous)
    @available(macOS 15.0, macCatalyst 18.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    @preconcurrency
    public init(targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                incomingSessionHandler: @escaping @Sendable (IncomingSessionRequest) -> IncomingSessionRequest.Decision) {
        var err: _XO? = nil
        let l = _xpc_listener_create_anonymous(_mos_queue_ptr(targetQueue), options.rawValue,
                                               XPCListener._sessionBlock(incomingSessionHandler), &err)
        if let e = err { _xpc_release(e) }
        guard let l = l else { fatalError("XPCListener: não foi possível criar o ouvinte anônimo") }
        _ref = _XPCRef(taking: l)
    }

    internal static func _sessionBlock(_ h: @escaping @Sendable (IncomingSessionRequest) -> IncomingSessionRequest.Decision)
        -> @convention(block) (_XO?) -> Void {
        { peer in
            guard let peer = peer else { return }
            let d = h(IncomingSessionRequest(peer: peer))
            if !d._accepted { d._reason.withCString { _xpc_listener_reject_peer(peer, $0) } }
        }
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public func activate() throws {
        var err: _XO? = nil
        if !_xpc_listener_activate(_ref.obj, &err) { throw XPCRichError(taking: err) }
    }

    @available(macOS 14.0, macCatalyst 17.0, *)
    @available(iOS, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public func cancel() {
        _xpc_listener_cancel(_ref.obj)
    }

    deinit {}
}

@available(macOS 14.0, macCatalyst 17.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCListener: CustomDebugStringConvertible {
    public var debugDescription: String { _mos_xpc_take_string(_xpc_listener_copy_description(_ref.obj)) ?? "<XPCListener>" }
}

@available(macOS 26.0, macCatalyst 26.0, *)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension XPCListener {
    public func setPeerRequirement(_ requirement: XPCPeerRequirement) {
        requirement._apply { _xpc_listener_set_peer_requirement(_ref.obj, $0) }
    }

    /// o requisito vale para todo par novo; o ouvinte nasce inativo e só ativa depois de recebê-lo
    @preconcurrency
    public convenience init(service: String, targetQueue: DispatchQueue? = nil, options: InitializationOptions = .none,
                            requirement: XPCPeerRequirement,
                            incomingSessionHandler: @escaping @Sendable (IncomingSessionRequest) -> IncomingSessionRequest.Decision) throws {
        try self.init(service: service, targetQueue: targetQueue, options: options.union(.inactive),
                      incomingSessionHandler: incomingSessionHandler)
        requirement._apply { _xpc_listener_set_peer_requirement(_ref.obj, $0) }
        if !options.contains(.inactive) { try activate() }
    }
}

@available(macOS 26.0, macCatalyst 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, *)
extension XPCListener: @unchecked Sendable {}

@available(macOS 26.0, macCatalyst 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, *)
extension XPCSession: @unchecked Sendable {}
