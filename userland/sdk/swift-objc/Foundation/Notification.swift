// mOS — overlay Foundation (fase 5, marco B): Notification e URLRequest, com a API e os nomes da Apple, e as pontes com
// NSNotification e NSURLRequest/NSMutableURLRequest do Foundation do mOS.

import _Concurrency

// MARK: - Notification

public struct Notification: Hashable, Equatable, CustomStringConvertible {
    public typealias Name = NSNotificationName

    public var name: Name
    public var object: Any?
    public var userInfo: [AnyHashable: Any]?

    public init(name: Name, object: Any? = nil, userInfo: [AnyHashable: Any]? = nil) {
        self.name = name
        self.object = object
        self.userInfo = userInfo
    }

    public var description: String { "name = \(name.rawValue), object = \(String(describing: object)), userInfo = \(String(describing: userInfo))" }

    public static func == (a: Notification, b: Notification) -> Bool {
        guard a.name == b.name else { return false }
        switch (a.object, b.object) {
        case (nil, nil): break
        case (let x?, let y?): guard (x as AnyObject) === (y as AnyObject) else { return false }
        default: return false
        }
        return (a.userInfo == nil) == (b.userInfo == nil)
    }

    public func hash(into h: inout Hasher) { h.combine(name) }
}

extension Notification: _ObjectiveCBridgeable {
    public static func _getObjectiveCType() -> Any.Type { NSNotification.self }
    @_semantics("convertToObjectiveC")
    public func _bridgeToObjectiveC() -> NSNotification {
        let info: NSDictionary? = userInfo.map { $0._bridgeToObjectiveC() }
        return NSNotification(name: name, object: object, userInfo: info)
    }

    internal static func _mosNote(_ n: NSNotification) -> Notification {
        Notification(name: n.name, object: n.object,
                     userInfo: n.userInfo.map { Dictionary<AnyHashable, Any>._unconditionallyBridgeFromObjectiveC($0) })
    }

    public static func _forceBridgeFromObjectiveC(_ x: NSNotification, result: inout Notification?) { result = _mosNote(x) }
    public static func _conditionallyBridgeFromObjectiveC(_ x: NSNotification, result: inout Notification?) -> Bool { result = _mosNote(x); return true }
    @_effects(readonly)
    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSNotification?) -> Notification {
        guard let source else { return Notification(name: Notification.Name(rawValue: "")) }
        return _mosNote(source)
    }
}

// MARK: - URLRequest

public struct URLRequest: Hashable, Equatable, CustomStringConvertible {
    public typealias CachePolicy = NSURLRequestCachePolicy

    public var url: URL?
    public var cachePolicy: CachePolicy
    public var timeoutInterval: Double
    public var httpMethod: String?
    public var httpBody: Data?
    public var allHTTPHeaderFields: [String: String]?
    public var mainDocumentURL: URL?
    public var httpShouldHandleCookies = true
    /// o cliente HTTP do mOS não fala HTTP/3: a dica fica guardada e não muda a conexão
    public var assumesHTTP3Capable = false
    public typealias NetworkServiceType = NSURLRequest.NetworkServiceType
    public typealias Attribution = NSURLRequest.Attribution
    // as dicas de rede abaixo ficam guardadas como no macOS; o cliente HTTP do mOS (nsurlsession.c) não tem
    // celular, rede cara/restrita, DNSSEC nem pipelining, então elas não mudam a conexão
    public var networkServiceType: NetworkServiceType = .default
    public var allowsCellularAccess = true
    public var allowsExpensiveNetworkAccess = true
    public var allowsConstrainedNetworkAccess = true
    @available(macOS 26.1, iOS 26.1, tvOS 26.1, watchOS 26.1, visionOS 26.1, *)
    public var allowsUltraConstrainedNetworkAccess: Bool {
        get { _allowsUltraConstrained }
        set { _allowsUltraConstrained = newValue }
    }
    internal var _allowsUltraConstrained = true
    public var attribution: Attribution = .developer
    public var requiresDNSSECValidation = false
    public var allowsPersistentDNS = false
    @available(macOS 15.2, iOS 18.2, watchOS 11.2, tvOS 18.2, visionOS 2.2, *)
    public var cookiePartitionIdentifier: String? {
        get { _cookiePartitionIdentifier }
        set { _cookiePartitionIdentifier = newValue }
    }
    internal var _cookiePartitionIdentifier: String?
    public var httpShouldUsePipelining = false

    public init(url: URL, cachePolicy: CachePolicy = .useProtocolCachePolicy, timeoutInterval: Double = 60.0) {
        self.url = url
        self.cachePolicy = cachePolicy
        self.timeoutInterval = timeoutInterval
        self.httpMethod = "GET"
    }

    public func value(forHTTPHeaderField field: String) -> String? {
        allHTTPHeaderFields?.first { $0.key.lowercased() == field.lowercased() }?.value
    }

    public mutating func setValue(_ value: String?, forHTTPHeaderField field: String) {
        var h = allHTTPHeaderFields ?? [:]
        if let k = h.keys.first(where: { $0.lowercased() == field.lowercased() }) { h[k] = nil }
        if let value { h[field] = value }
        allHTTPHeaderFields = h
    }

    public mutating func addValue(_ value: String, forHTTPHeaderField field: String) {
        if let old = self.value(forHTTPHeaderField: field) { setValue(old + "," + value, forHTTPHeaderField: field) }
        else { setValue(value, forHTTPHeaderField: field) }
    }

    public var description: String { url?.absoluteString ?? "(sem URL)" }

    public static func == (a: URLRequest, b: URLRequest) -> Bool {
        a.url == b.url && a.httpMethod == b.httpMethod && a.httpBody == b.httpBody && a.allHTTPHeaderFields == b.allHTTPHeaderFields
    }
    public func hash(into h: inout Hasher) { h.combine(url); h.combine(httpMethod) }
}

extension URLRequest: _ObjectiveCBridgeable {
    public static func _getObjectiveCType() -> Any.Type { NSURLRequest.self }
    @_semantics("convertToObjectiveC")
    public func _bridgeToObjectiveC() -> NSURLRequest {
        let r = NSMutableURLRequest(url: (url ?? URL(fileURLWithPath: "/"))._bridgeToObjectiveC())
        if let m = httpMethod { r.setHTTPMethod(_mosNSString(m)) }
        for (k, v) in allHTTPHeaderFields ?? [:] { r.setValue(_mosNSString(v), forHTTPHeaderField: _mosNSString(k)) }
        if let b = httpBody { r.setHTTPBody(b._bridgeToObjectiveC()) }
        return r
    }

    internal static func _mosRequest(_ r: NSURLRequest) -> URLRequest {
        var out = URLRequest(url: r.url.map { URL._unconditionallyBridgeFromObjectiveC($0) } ?? URL(fileURLWithPath: "/"))
        out.httpMethod = r.httpMethod.map { _mosString($0) }
        out.httpBody = r.httpBody.map { Data._unconditionallyBridgeFromObjectiveC($0) }
        if let h = r.allHTTPHeaderFields { out.allHTTPHeaderFields = Dictionary<String, String>._unconditionallyBridgeFromObjectiveC(h as NSDictionary) }
        return out
    }

    public static func _forceBridgeFromObjectiveC(_ x: NSURLRequest, result: inout URLRequest?) { result = _mosRequest(x) }
    public static func _conditionallyBridgeFromObjectiveC(_ x: NSURLRequest, result: inout URLRequest?) -> Bool { result = _mosRequest(x); return true }
    @_effects(readonly)
    public static func _unconditionallyBridgeFromObjectiveC(_ source: NSURLRequest?) -> URLRequest {
        source.map(_mosRequest) ?? URLRequest(url: URL(fileURLWithPath: "/"))
    }
}

// MARK: - NSURLSession.data(for:delegate:) (async)

extension URLSession {
    public func data(for request: URLRequest, delegate: (any NSURLSessionTaskDelegate)? = nil) async throws -> (Data, NSURLResponse) {
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<(Data, NSURLResponse), Error>) in
            let task = self.dataTask(with: request._bridgeToObjectiveC()) { data, response, error in
                if let error { c.resume(throwing: error); return }
                c.resume(returning: (data.map { Data._unconditionallyBridgeFromObjectiveC($0) } ?? Data(), response ?? NSURLResponse()))
            }
            task.resume()
        }
    }

    public func data(from url: URL, delegate: (any NSURLSessionTaskDelegate)? = nil) async throws -> (Data, NSURLResponse) {
        try await withCheckedThrowingContinuation { (c: CheckedContinuation<(Data, NSURLResponse), Error>) in
            let task = self.dataTask(with: url._bridgeToObjectiveC()) { data, response, error in
                if let error { c.resume(throwing: error); return }
                c.resume(returning: (data.map { Data._unconditionallyBridgeFromObjectiveC($0) } ?? Data(), response ?? NSURLResponse()))
            }
            task.resume()
        }
    }
}

// MARK: - URLSessionWebSocketTask.Message e send/receive (sobre o NSURLSessionWebSocketMessage de nsurlsession.c)

extension URLSessionWebSocketTask {
    public enum Message: Sendable {
        case data(Data)
        case string(String)
    }

    // sem @Sendable nos tipos: na Apple a declaração é @preconcurrency, e o nome mangled sai sem ele
    public func send(_ message: Message, completionHandler: @escaping (Error?) -> Void) {
        let m: NSURLSessionWebSocketMessage
        switch message {
        case .data(let d): m = NSURLSessionWebSocketMessage(data: d._bridgeToObjectiveC())
        case .string(let s): m = NSURLSessionWebSocketMessage(string: _mosNSString(s))
        }
        __mosSend(m) { error in completionHandler(error) }
    }

    public func receive(completionHandler: @escaping (Result<Message, Error>) -> Void) {
        __mosReceive { message, error in
            if let error { completionHandler(.failure(error)); return }
            guard let message else {
                completionHandler(.failure(NSError(domain: NSURLErrorDomain, code: -1011, userInfo: nil)))   // badServerResponse
                return
            }
            if message.type == .string {
                completionHandler(.success(.string(message.string.map(_mosString) ?? "")))
            } else {
                completionHandler(.success(.data(message.data.map { Data._unconditionallyBridgeFromObjectiveC($0) } ?? Data())))
            }
        }
    }
}


extension NSURLRequest: _HasCustomAnyHashableRepresentation {
    @nonobjc public func _toCustomAnyHashable() -> AnyHashable? { AnyHashable(URLRequest._unconditionallyBridgeFromObjectiveC(self)) }
}

extension NSNotification: _HasCustomAnyHashableRepresentation {
    @nonobjc public func _toCustomAnyHashable() -> AnyHashable? { AnyHashable(Notification._unconditionallyBridgeFromObjectiveC(self)) }
}
