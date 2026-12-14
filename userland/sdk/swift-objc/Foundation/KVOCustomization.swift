// mOS — overlay Foundation: o NSKeyValueObservingCustomization ligado ao KVO do libSystem (userland/libsystem/kvo.c),
// com o comportamento da Apple (a _KVOKeyPathBridgeMachinery do overlay Swift do macOS):
//
// - todo KeyPath que passa pelo KVO do Swift (observe, will/didChangeValue(for:)...) fica numa tabela global
//   caminho KVC -> AnyKeyPath (a última classe a usar o mesmo nome fica com ele, como na Apple);
// - no primeiro uso, os métodos de classe +keyPathsForValuesAffectingValueForKey: e
//   +automaticallyNotifiesObserversForKey: do NSObject passam por uma ponte: se a classe adota
//   NSKeyValueObservingCustomization e a chave está na tabela, vale o que o método Swift devolve (e só ele: os
//   +keyPathsForValuesAffecting<Chave>/+automaticallyNotifiesObserversOf<Chave> não são consultados); senão, vale a
//   implementação de antes (a do kvo.c, com os padrões do Cocoa);
// - uma chave observada só por String (addObserver:forKeyPath:) que nenhum KeyPath Swift registrou não passa pelo
//   protocolo;
// - um KeyPath sem @objc devolvido por keyPathsAffectingValue(for:) é o mesmo erro fatal da Apple.
//
// O kvo.c chama os dois métodos de classe pelo objc_msgSend na classe do objeto, então a troca do IMP no NSObject
// basta; uma classe que sobrescreve o método ObjC continua com o dela. Conferido contra o Foundation do macOS por
// tools/fdn_kvocustom_hosttest.sh.

import Darwin
import ObjectiveC

/// O tipo pode trocar as regras do KVO automático por chave Swift (o equivalente dos métodos de classe
/// keyPathsForValuesAffectingValueForKey: e automaticallyNotifiesObserversForKey:).
public protocol NSKeyValueObservingCustomization: NSObjectProtocol {
    static func keyPathsAffectingValue(for key: AnyKeyPath) -> Set<AnyKeyPath>
    static func automaticallyNotifiesObservers(for key: AnyKeyPath) -> Bool
}

/// o caminho KVC de um KeyPath Swift, ou o mesmo erro fatal da Apple para caminhos sem @objc; registra o KeyPath
/// para o NSKeyValueObservingCustomization
internal func _mosKVCPath(_ keyPath: AnyKeyPath) -> String {
    guard let path = keyPath._kvcKeyPathString else {
        fatalError("Could not extract a String from KeyPath \(keyPath)")
    }
    _MOSKVOBridge.register(path, keyPath)
    return path
}

internal enum _MOSKVOBridge {
    typealias AffectingIMP = @convention(c) (AnyClass, Selector, NSString?) -> Unmanaged<AnyObject>?
    typealias AutoIMP = @convention(c) (AnyClass, Selector, NSString?) -> ObjCBool

    final class State: @unchecked Sendable {
        let mutex: UnsafeMutablePointer<pthread_mutex_t>
        var table: [String: AnyKeyPath] = [:]
        var affecting: AffectingIMP?
        var automatic: AutoIMP?
        init() {
            mutex = .allocate(capacity: 1)
            pthread_mutex_init(mutex, nil)
        }
        func locked<T>(_ body: () -> T) -> T {
            pthread_mutex_lock(mutex)
            defer { pthread_mutex_unlock(mutex) }
            return body()
        }
    }

    static let state = State()
    static let installed: Bool = install()

    static func register(_ path: String, _ keyPath: AnyKeyPath) {
        _ = installed
        state.locked { state.table[path] = keyPath }
    }

    private static func sym(_ n: String) -> UnsafeMutableRawPointer? {
        dlsym(UnsafeMutableRawPointer(bitPattern: -2), n)   // RTLD_DEFAULT
    }

    /// troca os dois métodos de classe do NSObject pela ponte, guardando os IMPs de antes
    private static func install() -> Bool {
        typealias GetClass = @convention(c) (AnyObject) -> AnyClass?
        typealias Replace = @convention(c) (AnyClass, Selector, OpaquePointer, UnsafePointer<CChar>?) -> OpaquePointer?
        typealias GetImp = @convention(c) (AnyClass, Selector) -> OpaquePointer?
        guard let gc = sym("object_getClass"), let rp = sym("class_replaceMethod"),
              let gi = sym("class_getMethodImplementation"), let ns = _MOSObjC.cls("NSObject"),
              let meta = unsafeBitCast(gc, to: GetClass.self)(ns) else { return false }
        let replace = unsafeBitCast(rp, to: Replace.self)
        let getImp = unsafeBitCast(gi, to: GetImp.self)
        let affSel = _MOSObjC.sel("keyPathsForValuesAffectingValueForKey:")
        let autoSel = _MOSObjC.sel("automaticallyNotifiesObserversForKey:")
        let aff: AffectingIMP = { cls, sel, key in _MOSKVOBridge.affecting(cls, sel, key) }
        let auto: AutoIMP = { cls, sel, key in _MOSKVOBridge.automatic(cls, sel, key) }
        state.locked {
            // o IMP de antes vem do class_getMethodImplementation (o class_replaceMethod devolve nil quando o método
            // é herdado), lido antes da troca
            if let o = getImp(meta, affSel) { state.affecting = unsafeBitCast(o, to: AffectingIMP.self) }
            if let o = getImp(meta, autoSel) { state.automatic = unsafeBitCast(o, to: AutoIMP.self) }
            _ = "@@:@".withCString { replace(meta, affSel, unsafeBitCast(aff, to: OpaquePointer.self), $0) }
            _ = "c@:@".withCString { replace(meta, autoSel, unsafeBitCast(auto, to: OpaquePointer.self), $0) }
        }
        return true
    }

    /// o KeyPath registrado para a chave, se a classe adota o protocolo
    private static func customized(_ cls: AnyClass, _ key: NSString?) -> (NSKeyValueObservingCustomization.Type, AnyKeyPath)? {
        guard let c = cls as Any as? NSKeyValueObservingCustomization.Type, let k = key else { return nil }
        let s = _mosString(k)
        guard let p = state.locked({ state.table[s] }) else { return nil }
        return (c, p)
    }

    static func affecting(_ cls: AnyClass, _ sel: Selector, _ key: NSString?) -> Unmanaged<AnyObject>? {
        if let (c, p) = customized(cls, key) {
            let paths: [AnyObject] = c.keyPathsAffectingValue(for: p).map { kp in
                guard let s = kp._kvcKeyPathString else { fatalError("Could not extract a String from KeyPath \(kp)") }
                return _mosNSString(s)
            }
            // setWithArray: devolve sem posse (autorelease), como o método ObjC que a ponte substitui
            guard let k = _MOSObjC.cls("NSSet"), let set = _MOSObjC.obj(k, "setWithArray:", paths._bridgeToObjectiveC()) else {
                return nil
            }
            return Unmanaged.passUnretained(set)
        }
        guard let orig = state.locked({ state.affecting }) else { return nil }
        return orig(cls, sel, key)
    }

    static func automatic(_ cls: AnyClass, _ sel: Selector, _ key: NSString?) -> ObjCBool {
        if let (c, p) = customized(cls, key) { return ObjCBool(c.automaticallyNotifiesObservers(for: p)) }
        guard let orig = state.locked({ state.automatic }) else { return true }
        return orig(cls, sel, key)
    }
}
