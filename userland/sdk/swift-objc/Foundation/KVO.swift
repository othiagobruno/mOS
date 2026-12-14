// mOS — overlay Foundation (fase 5, marco B): o KVO do Swift com a API e os nomes da Apple, sobre o
// addObserver:forKeyPath:options:context: do Foundation do mOS (userland/libsystem/kvo.c). O caminho de chave vem do
// _kvcKeyPathString da stdlib (KeyPaths de propriedades @objc, compostos como \.a.b viram "a.b").
//
// - observe(_:options:changeHandler:) devolve a NSKeyValueObservation; o bloco recebe o objeto que o KVO manda (a
//   observação guarda o objeto fraco, como na Apple, e não o prende) e a mudança com kind, new, old, indexes e prior.
// - willChangeValue(for:)/didChangeValue(for:) e as variantes de índice e de conjunto chamam os métodos ObjC do mesmo
//   nome; se o objeto não tem a variante de índice/conjunto, cai no willChangeValueForKey:/didChangeValueForKey:.
// - changes(for:options:) é a sequência assíncrona de mudanças: a observação começa no makeAsyncIterator() e as
//   mudanças que chegam antes do next() ficam num buffer sem limite.
// - NSKeyValueObservingCustomization só declara o protocolo: o libSystem não consulta os métodos dele.

import Darwin
import ObjectiveC

public protocol _KeyValueCodingAndObserving {}

extension NSObject: _KeyValueCodingAndObserving {}

public struct NSKeyValueObservedChange<Value> {
    public typealias Kind = NSKeyValueChange
    public let kind: Kind
    public let newValue: Value?
    public let oldValue: Value?
    public let indexes: IndexSet?
    /// verdadeiro na notificação que vem antes da mudança (só com a opção .prior)
    public let isPrior: Bool
}

/// O tipo pode trocar as regras do KVO automático por chave Swift (o equivalente dos métodos de classe
/// keyPathsForValuesAffectingValueForKey: e automaticallyNotifiesObserversForKey:).
public protocol NSKeyValueObservingCustomization: NSObjectProtocol {
    static func keyPathsAffectingValue(for key: AnyKeyPath) -> Set<AnyKeyPath>
    static func automaticallyNotifiesObservers(for key: AnyKeyPath) -> Bool
}

/// o observador ObjC que o Foundation do mOS chama; repassa o objeto e o dicionário da mudança ao bloco Swift
internal final class _MOSKVOHelper: NSObject {
    let callback: (NSObject, NSDictionary?) -> Void
    init(_ callback: @escaping (NSObject, NSDictionary?) -> Void) { self.callback = callback; super.init() }
    // (neste módulo o importador não faz a ponte NSString/NSDictionary: os tipos são os do ObjC)
    override func observeValue(forKeyPath keyPath: NSString?, of object: Any?, change: NSDictionary?, context: UnsafeMutableRawPointer?) {
        guard let o = object.map({ $0 as AnyObject }) as? NSObject else { return }
        callback(o, change)
    }
}

/// as chaves do dicionário de mudança (NSKeyValueChange*Key) e a leitura dele
internal enum _MOSKVOChange {
    static func entry(_ change: NSDictionary?, _ key: String) -> AnyObject? {
        guard let c = change, let v = c.object(forKey: _mosNSString(key)) else { return nil }
        let o = v as AnyObject
        return o is NSNull ? nil : o
    }

    static func make<Value>(_ change: NSDictionary?, _ value: Value.Type) -> NSKeyValueObservedChange<Value> {
        let kindRaw = (entry(change, "kind") as? NSNumber)?.uintValue ?? 1
        let ix = (entry(change, "indexes") as? NSIndexSet).map(IndexSet._mosIndexSet)
        let prior = (entry(change, "notificationIsPrior") as? NSNumber)?.boolValue ?? false
        return NSKeyValueObservedChange(kind: NSKeyValueChange(rawValue: kindRaw) ?? .setting,
                                        newValue: entry(change, "new").flatMap { $0 as? Value },
                                        oldValue: entry(change, "old").flatMap { $0 as? Value },
                                        indexes: ix, isPrior: prior)
    }
}

public class NSKeyValueObservation: NSObject {
    internal weak var _object: NSObject?
    internal let _keyPath: String
    internal var _helper: _MOSKVOHelper?

    internal init(object: NSObject, keyPath: String, helper: _MOSKVOHelper) {
        _object = object
        _keyPath = keyPath
        _helper = helper
        super.init()
    }

    /// uma observação sem objeto (a Apple exporta este init; ela não observa nada e o invalidate() não faz nada)
    public override init() {
        _keyPath = ""
        super.init()
    }

    /// para de observar (também acontece ao soltar a observação)
    @objc public func invalidate() {
        if let o = _object, let h = _helper { o.removeObserver(h, forKeyPath: _mosNSString(_keyPath), context: nil) }
        _helper = nil
        _object = nil
    }

    deinit { invalidate() }
}

/// o caminho KVC de um KeyPath Swift, ou o mesmo erro fatal da Apple para caminhos sem @objc
internal func _mosKVCPath(_ keyPath: AnyKeyPath) -> String {
    guard let path = keyPath._kvcKeyPathString else {
        fatalError("Could not extract a String from KeyPath \(keyPath)")
    }
    return path
}

extension _KeyValueCodingAndObserving {
    public func observe<Value>(_ keyPath: KeyPath<Self, Value>, options: NSKeyValueObservingOptions = [],
                               changeHandler: @escaping (Self, NSKeyValueObservedChange<Value>) -> Void) -> NSKeyValueObservation {
        let obj = self as AnyObject as! NSObject
        let path = _mosKVCPath(keyPath)
        let helper = _MOSKVOHelper { object, change in
            changeHandler(object as AnyObject as! Self, _MOSKVOChange.make(change, Value.self))
        }
        obj.addObserver(helper, forKeyPath: _mosNSString(path), options: options, context: nil)
        return NSKeyValueObservation(object: obj, keyPath: path, helper: helper)
    }

    public func willChangeValue<Value>(for keyPath: __owned KeyPath<Self, Value>) {
        _MOSKVOSend.change(self, "willChangeValueForKey:", _mosKVCPath(keyPath))
    }

    public func willChange<Value>(_ changeKind: NSKeyValueChange, valuesAt indexes: IndexSet,
                                  for keyPath: __owned KeyPath<Self, Value>) {
        _MOSKVOSend.indexed(self, "willChange:valuesAtIndexes:forKey:", "willChangeValueForKey:", changeKind, indexes,
                            _mosKVCPath(keyPath))
    }

    public func willChangeValue<Value: Hashable>(for keyPath: __owned KeyPath<Self, Value>,
                                                 withSetMutation mutation: NSKeyValueSetMutationKind, using set: Set<Value>) {
        _MOSKVOSend.setMutation(self, "willChangeValueForKey:withSetMutation:usingObjects:", "willChangeValueForKey:",
                                mutation, set.map { _mosObject($0) }, _mosKVCPath(keyPath))
    }

    public func didChangeValue<Value>(for keyPath: __owned KeyPath<Self, Value>) {
        _MOSKVOSend.change(self, "didChangeValueForKey:", _mosKVCPath(keyPath))
    }

    public func didChange<Value>(_ changeKind: NSKeyValueChange, valuesAt indexes: IndexSet,
                                 for keyPath: __owned KeyPath<Self, Value>) {
        _MOSKVOSend.indexed(self, "didChange:valuesAtIndexes:forKey:", "didChangeValueForKey:", changeKind, indexes,
                            _mosKVCPath(keyPath))
    }

    public func didChangeValue<Value: Hashable>(for keyPath: __owned KeyPath<Self, Value>,
                                                withSetMutation mutation: NSKeyValueSetMutationKind, using set: Set<Value>) {
        _MOSKVOSend.setMutation(self, "didChangeValueForKey:withSetMutation:usingObjects:", "didChangeValueForKey:",
                                mutation, set.map { _mosObject($0) }, _mosKVCPath(keyPath))
    }
}

/// os will/didChange do NSObject pelo objc_msgSend (o Foundation.h do overlay declara só o básico do KVO)
internal enum _MOSKVOSend {
    static func responds(_ o: AnyObject, _ s: String) -> Bool {
        typealias F = @convention(c) (AnyObject, Selector, Selector) -> ObjCBool
        return unsafeBitCast(_MOSObjC.msgSend, to: F.self)(o, _MOSObjC.sel("respondsToSelector:"), _MOSObjC.sel(s)).boolValue
    }

    static func change(_ o: Any, _ sel: String, _ key: String) {
        _MOSObjC.void(o as AnyObject, sel, _mosNSString(key))
    }

    static func indexed(_ o: Any, _ sel: String, _ plain: String, _ kind: NSKeyValueChange, _ ix: IndexSet, _ key: String) {
        let obj = o as AnyObject
        guard responds(obj, sel) else { return change(obj, plain, key) }
        typealias F = @convention(c) (AnyObject, Selector, UInt, NSIndexSet, NSString) -> Void
        unsafeBitCast(_MOSObjC.msgSend, to: F.self)(obj, _MOSObjC.sel(sel), kind.rawValue, ix._bridgeToObjectiveC(), _mosNSString(key))
    }

    static func setMutation(_ o: Any, _ sel: String, _ plain: String, _ kind: NSKeyValueSetMutationKind, _ objs: [AnyObject],
                            _ key: String) {
        let obj = o as AnyObject
        guard responds(obj, sel), let k = _MOSObjC.cls("NSSet"),
              let set = _MOSObjC.obj(k, "setWithArray:", objs._bridgeToObjectiveC()) else { return change(obj, plain, key) }
        typealias F = @convention(c) (AnyObject, Selector, NSString, UInt, AnyObject) -> Void
        unsafeBitCast(_MOSObjC.msgSend, to: F.self)(obj, _MOSObjC.sel(sel), _mosNSString(key), kind.rawValue, set)
    }
}

// MARK: - changes(for:options:): as mudanças como AsyncSequence

public protocol _KeyValueCodingAndObservingSequence {}

extension NSObject: _KeyValueCodingAndObservingSequence {}

extension _KeyValueCodingAndObservingSequence where Self: NSObject {
    public func changes<Value>(for keyPath: KeyPath<Self, Value>,
                               options: NSKeyValueObservingOptions = []) -> NSObject.KeyValueObservedChanges<Self, Value> {
        NSObject.KeyValueObservedChanges(object: self, keyPath: keyPath, options: options)
    }
}

extension NSObject {
    public final class KeyValueObservedChanges<Subject: NSObject, Value>: AsyncSequence {
        public typealias Element = NSKeyValueObservedChange<Value>
        internal let _object: Subject
        internal let _keyPath: KeyPath<Subject, Value>
        internal let _options: NSKeyValueObservingOptions

        internal init(object: Subject, keyPath: KeyPath<Subject, Value>, options: NSKeyValueObservingOptions) {
            _object = object
            _keyPath = keyPath
            _options = options
        }

        /// a observação vive enquanto o iterador viver (ou até o consumidor sair do laço)
        internal final class _Box: @unchecked Sendable {
            var observation: NSKeyValueObservation?
            func stop() { observation?.invalidate(); observation = nil }
            deinit { stop() }
        }

        public func makeAsyncIterator() -> Iterator {
            let box = _Box()
            var cont: AsyncStream<_MOSUnchecked<Element>>.Continuation!
            let stream = AsyncStream(_MOSUnchecked<Element>.self, bufferingPolicy: .unbounded) { cont = $0 }
            let c = cont!
            box.observation = _object.observe(_keyPath, options: _options) { _, change in c.yield(_MOSUnchecked(change)) }
            c.onTermination = { _ in box.stop() }
            return Iterator(_it: stream.makeAsyncIterator(), _box: box)
        }

        public struct Iterator: AsyncIteratorProtocol {
            internal var _it: AsyncStream<_MOSUnchecked<Element>>.Iterator
            internal let _box: _Box
            public mutating func next() async -> NSKeyValueObservedChange<Value>? { await _it.next()?.value }
            public typealias Element = NSKeyValueObservedChange<Value>
            @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
            @_implements(AsyncIteratorProtocol, Failure) public typealias __AsyncIteratorProtocol_Failure = Never
        }

        public typealias AsyncIterator = Iterator
        @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
        @_implements(AsyncSequence, Failure) public typealias __AsyncSequence_Failure = Never
    }
}

/// um valor que atravessa o AsyncStream sem exigir Sendable do Value do usuário (a Apple também não exige)
internal struct _MOSUnchecked<T>: @unchecked Sendable {
    let value: T
    init(_ v: T) { value = v }
}
