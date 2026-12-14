// mOS — overlay Foundation: o protocolo ReferenceConvertible da Apple (o tipo-valor Swift que tem uma classe NS de
// referência) e as conformidades dos tipos que já fazem a ponte com o ObjC neste módulo.

/// Um tipo-valor que tem um tipo de referência ObjC correspondente (Data/NSData, URL/NSURL...)
@available(macOS 10.10, iOS 8.0, watchOS 2.0, tvOS 9.0, *)
public protocol ReferenceConvertible: CustomDebugStringConvertible, CustomStringConvertible, Hashable, _ObjectiveCBridgeable {
    associatedtype ReferenceType: NSObject, NSCopying
}

extension URLRequest: ReferenceConvertible { public typealias ReferenceType = NSURLRequest }
extension Notification: ReferenceConvertible { public typealias ReferenceType = NSNotification }
extension URLQueryItem: ReferenceConvertible { public typealias ReferenceType = NSURLQueryItem }
extension URLComponents: ReferenceConvertible { public typealias ReferenceType = NSURLComponents }
extension DateComponents: ReferenceConvertible { public typealias ReferenceType = NSDateComponents }
extension UUID: ReferenceConvertible { public typealias ReferenceType = NSUUID }
extension Locale: ReferenceConvertible { public typealias ReferenceType = NSLocale }
extension Calendar: ReferenceConvertible { public typealias ReferenceType = NSCalendar }
extension IndexSet: ReferenceConvertible { public typealias ReferenceType = NSIndexSet }
extension TimeZone: ReferenceConvertible { public typealias ReferenceType = NSTimeZone }
extension IndexPath: ReferenceConvertible { public typealias ReferenceType = NSIndexPath }
extension CharacterSet: ReferenceConvertible { public typealias ReferenceType = NSCharacterSet }
extension Data: ReferenceConvertible { public typealias ReferenceType = NSData }
extension Date: ReferenceConvertible { public typealias ReferenceType = NSDate }
extension URL: ReferenceConvertible { public typealias ReferenceType = NSURL }

// MARK: - descrições que o ReferenceConvertible pede (CustomDebugStringConvertible, CustomReflectable)

extension URLRequest: CustomDebugStringConvertible, CustomReflectable {
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        var c: [(label: String?, value: Any)] = []
        c.append((label: "url", value: url as Any))
        c.append((label: "cachePolicy", value: cachePolicy.rawValue))
        c.append((label: "timeoutInterval", value: timeoutInterval))
        c.append((label: "mainDocumentURL", value: mainDocumentURL as Any))
        c.append((label: "httpMethod", value: httpMethod as Any))
        c.append((label: "allHTTPHeaderFields", value: allHTTPHeaderFields as Any))
        c.append((label: "httpBody", value: httpBody as Any))
        c.append((label: "httpShouldHandleCookies", value: httpShouldHandleCookies))
        return Mirror(self, children: c, displayStyle: .struct)
    }
}

extension Notification: CustomDebugStringConvertible, CustomReflectable {
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        var c: [(label: String?, value: Any)] = [(label: "name", value: name.rawValue)]
        if let object { c.append((label: "object", value: object)) }
        if let userInfo { c.append((label: "userInfo", value: userInfo)) }
        return Mirror(self, children: c, displayStyle: .class)
    }
}

extension IndexSet: CustomDebugStringConvertible, CustomReflectable {
    public var debugDescription: String { description }
    public var customMirror: Mirror {
        Mirror(self, children: ["ranges": Array(rangeView)], displayStyle: .struct)
    }
}
