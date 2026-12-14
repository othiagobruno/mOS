// mOS — overlay Foundation: chamadas a classes ObjC do libSystem que o Foundation.h do overlay não declara (os
// formatters do fdn_formatters.c, as unidades do fdn_units.c). Declarar essas classes no módulo C Foundation as
// duplicaria com o _MOSFoundationSwiftUI do SwiftUI; aqui elas são achadas por nome e chamadas pelo objc_msgSend.

import Darwin
import ObjectiveC

internal enum _MOSObjC {
    private static let handle = UnsafeMutableRawPointer(bitPattern: -2)   // RTLD_DEFAULT
    private static func sym(_ n: String) -> UnsafeMutableRawPointer {
        guard let p = dlsym(handle, n) else { preconditionFailure("libSystem sem \(n)") }
        return p
    }
    static let msgSend = sym("objc_msgSend")
    static let msgSendFpret = sym("objc_msgSend")   // no x86_64 o double volta em xmm0 pelo mesmo objc_msgSend
    private typealias GetClass = @convention(c) (UnsafePointer<CChar>) -> AnyClass?
    private typealias RegSel = @convention(c) (UnsafePointer<CChar>) -> Selector
    private static let getClass = unsafeBitCast(sym("objc_getClass"), to: GetClass.self)
    private static let regSel = unsafeBitCast(sym("sel_registerName"), to: RegSel.self)

    static func cls(_ name: String) -> AnyClass? { name.withCString { getClass($0) } }
    static func sel(_ name: String) -> Selector { name.withCString { regSel($0) } }

    // objeto devolvido sem posse (+0): getters e construtores de conveniência
    static func obj(_ o: AnyObject, _ s: String) -> AnyObject? {
        typealias F = @convention(c) (AnyObject, Selector) -> Unmanaged<AnyObject>?
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s))?.takeUnretainedValue()
    }
    static func obj(_ o: AnyObject, _ s: String, _ a: AnyObject?) -> AnyObject? {
        typealias F = @convention(c) (AnyObject, Selector, AnyObject?) -> Unmanaged<AnyObject>?
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s), a)?.takeUnretainedValue()
    }
    static func obj(_ o: AnyObject, _ s: String, _ a: AnyObject?, _ b: AnyObject?) -> AnyObject? {
        typealias F = @convention(c) (AnyObject, Selector, AnyObject?, AnyObject?) -> Unmanaged<AnyObject>?
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s), a, b)?.takeUnretainedValue()
    }
    static func obj(_ o: AnyObject, _ s: String, _ a: Int) -> AnyObject? {
        typealias F = @convention(c) (AnyObject, Selector, Int) -> Unmanaged<AnyObject>?
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s), a)?.takeUnretainedValue()
    }
    static func obj(_ o: AnyObject, _ s: String, _ a: AnyObject?, _ i: Int, _ j: Int) -> AnyObject? {
        typealias F = @convention(c) (AnyObject, Selector, AnyObject?, Int, Int) -> Unmanaged<AnyObject>?
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s), a, i, j)?.takeUnretainedValue()
    }
    static func obj(_ o: AnyObject, _ s: String, _ d: Double) -> AnyObject? {
        typealias F = @convention(c) (AnyObject, Selector, Double) -> Unmanaged<AnyObject>?
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s), d)?.takeUnretainedValue()
    }
    static func obj(_ o: AnyObject, _ s: String, _ d: Double, _ a: AnyObject?) -> AnyObject? {
        typealias F = @convention(c) (AnyObject, Selector, Double, AnyObject?) -> Unmanaged<AnyObject>?
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s), d, a)?.takeUnretainedValue()
    }
    /// alloc + init (o objeto volta com posse, +1)
    static func new(_ className: String) -> AnyObject? {
        guard let k = cls(className) else { return nil }
        typealias F = @convention(c) (AnyObject, Selector) -> Unmanaged<AnyObject>?
        let f = unsafeBitCast(msgSend, to: F.self)
        guard let a = f(k, sel("alloc"))?.takeUnretainedValue() else { return nil }
        return f(a, sel("init"))?.takeRetainedValue()
    }
    static func void(_ o: AnyObject, _ s: String, _ a: AnyObject?) {
        typealias F = @convention(c) (AnyObject, Selector, AnyObject?) -> Void
        unsafeBitCast(msgSend, to: F.self)(o, sel(s), a)
    }
    static func void(_ o: AnyObject, _ s: String, _ a: Int) {
        typealias F = @convention(c) (AnyObject, Selector, Int) -> Void
        unsafeBitCast(msgSend, to: F.self)(o, sel(s), a)
    }
    static func void(_ o: AnyObject, _ s: String, _ a: Bool) {
        typealias F = @convention(c) (AnyObject, Selector, ObjCBool) -> Void
        unsafeBitCast(msgSend, to: F.self)(o, sel(s), ObjCBool(a))
    }
    static func void(_ o: AnyObject, _ s: String, _ d: Double) {
        typealias F = @convention(c) (AnyObject, Selector, Double) -> Void
        unsafeBitCast(msgSend, to: F.self)(o, sel(s), d)
    }
    static func int(_ o: AnyObject, _ s: String) -> Int {
        typealias F = @convention(c) (AnyObject, Selector) -> Int
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s))
    }
    static func int(_ o: AnyObject, _ s: String, _ a: AnyObject?) -> Int {
        typealias F = @convention(c) (AnyObject, Selector, AnyObject?) -> Int
        return unsafeBitCast(msgSend, to: F.self)(o, sel(s), a)
    }
    static func double(_ o: AnyObject, _ s: String) -> Double {
        typealias F = @convention(c) (AnyObject, Selector) -> Double
        return unsafeBitCast(msgSendFpret, to: F.self)(o, sel(s))
    }
    static func double(_ o: AnyObject, _ s: String, _ d: Double, _ a: AnyObject?) -> Double {
        typealias F = @convention(c) (AnyObject, Selector, Double, AnyObject?) -> Double
        return unsafeBitCast(msgSendFpret, to: F.self)(o, sel(s), d, a)
    }

    /// String Swift de um NSString devolvido por uma chamada (vazio se nil)
    static func string(_ o: AnyObject?) -> String? { (o as? NSString).map { _mosString($0) } }
}
