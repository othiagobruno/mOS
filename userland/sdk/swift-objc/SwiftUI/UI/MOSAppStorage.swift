// mOS — AppStorage e defaultAppStorage do SwiftUI.framework, com as assinaturas da Apple (o upstream não tem).
// O valor fica no UserDefaults (o NSUserDefaults do libSystem). A caixa de cada chave é observável (Observation):
// a view que lê `wrappedValue` é redesenhada quando a chave muda, por esta ou por outra AppStorage do processo.
public import Foundation
public import OpenSwiftUICore
import Observation
import OpenAttributeGraphShims

/// Conversões entre o valor Swift e o que o UserDefaults guarda.
struct _MOSDefaultsCodec<Value> {
    let read: (Any) -> Value?
    let write: (Value) -> Any?
}

final class _MOSAppStorageHolder<Value> {
    var box: _MOSAppStorageBox<Value>?
}

/// Caixa observável de uma chave: lê e grava no UserDefaults e avisa as outras caixas da mesma chave.
final class _MOSAppStorageBox<Value>: Observation.Observable {
    private let registrar = ObservationRegistrar()
    let key: String
    let store: UserDefaults
    let defaultValue: Value
    let codec: _MOSDefaultsCodec<Value>
    private var cached: Value
    private var token: NSObjectProtocol?
    /// sobe a cada mudança do valor (por esta caixa ou pelo UserDefaults): o update() do UserDefaultLocation compara
    private(set) var geracao = 0

    static var changed: Notification.Name { Notification.Name("_MOSAppStorageDidChange") }

    init(key: String, store: UserDefaults, defaultValue: Value, codec: _MOSDefaultsCodec<Value>) {
        self.key = key
        self.store = store
        self.defaultValue = defaultValue
        self.codec = codec
        cached = store.object(forKey: key).flatMap(codec.read) ?? defaultValue
        token = NotificationCenter.default.addObserver(forName: Self.changed, object: nil, queue: nil) { [weak self] n in
            guard let self, (n.object as? NSString).map({ $0 as String }) == key else { return }
            self.reload()
        }
    }

    deinit { if let token { NotificationCenter.default.removeObserver(token) } }

    var value: Value {
        get {
            registrar.access(self, keyPath: \.value)
            return cached
        }
        set {
            registrar.withMutation(of: self, keyPath: \.value) { cached = newValue }
            geracao &+= 1
            if let o = codec.write(newValue) { store.setObject(o, forKey: key) } else { store.removeObject(forKey: key) }
            NotificationCenter.default.post(Notification(name: Self.changed, object: key as NSString))
        }
    }

    func reload() {
        let v = store.object(forKey: key).flatMap(codec.read) ?? defaultValue
        registrar.withMutation(of: self, keyPath: \.value) { cached = v }
        geracao &+= 1
    }
}

private struct MOSDefaultAppStorageKey: EnvironmentKey {
    static var defaultValue: UserDefaults? { nil }
}

extension EnvironmentValues {
    var _mosDefaultAppStorage: UserDefaults? {
        get { self[MOSDefaultAppStorageKey.self] }
        set { self[MOSDefaultAppStorageKey.self] = newValue }
    }
}

@available(macOS 11.0, *)
extension View {
    /// O UserDefaults que as AppStorage desta hierarquia usam quando não recebem `store:`.
    public func defaultAppStorage(_ store: UserDefaults) -> some View {
        environment(\._mosDefaultAppStorage, store)
    }
}

/// A chave de uma AppStorage: o campo único do `AppStorage` `@frozen` da Apple (`location: UserDefaultLocation<Value>`,
/// uma referência Swift). O app compila esse leiaute para dentro do binário e copia o campo direto (initializeWithCopy
/// do struct que o contém); por isso o resto do estado mora aqui, não no struct.
/// Os membros `@usableFromInline` (wasRead, get, set(_:transaction:), update, ==) são os do SDK: a classe não é final,
/// como na Apple, e eles ganham os dispatch thunks que o código do SwiftUI compilado para dentro dos apps chama.
@usableFromInline
class UserDefaultLocation<Value>: @unchecked Sendable {
    let key: String
    let explicitStore: UserDefaults?
    let defaultValue: Value
    let codec: _MOSDefaultsCodec<Value>
    /// o `defaultAppStorage(_:)` da hierarquia, posto pela caixa do grafo (_MOSAppStorageEnvBox)
    var environmentStore: UserDefaults?
    private var box: _MOSAppStorageBox<Value>?

    init(key: String, store: UserDefaults?, defaultValue: Value, codec: _MOSDefaultsCodec<Value>) {
        self.key = key
        explicitStore = store
        self.defaultValue = defaultValue
        self.codec = codec
    }

    /// se o valor foi lido desde o último update()
    @usableFromInline internal var wasRead = false
    private var geracaoVista = -1

    @usableFromInline internal func get() -> Value {
        wasRead = true
        return resolved.value
    }

    @usableFromInline internal func set(_ value: Value, transaction: Transaction) {
        withTransaction(transaction) { resolved.value = value }
    }

    /// o valor atual e se ele mudou desde o update() anterior (o primeiro conta como mudança)
    @usableFromInline internal func update() -> (Value, Bool) {
        let caixa = resolved
        let mudou = caixa.geracao != geracaoVista
        geracaoVista = caixa.geracao
        wasRead = false
        return (caixa.value, mudou)
    }

    @usableFromInline internal static func == (lhs: UserDefaultLocation<Value>, rhs: UserDefaultLocation<Value>) -> Bool {
        lhs === rhs || (lhs.key == rhs.key && lhs.explicitStore === rhs.explicitStore)
    }

    /// a caixa da chave (criada na primeira leitura, com o store explícito, o do ambiente ou o padrão)
    var resolved: _MOSAppStorageBox<Value> {
        let store = explicitStore ?? environmentStore ?? UserDefaults.standard
        if let b = box, b.store === store { return b }
        let b = _MOSAppStorageBox(key: key, store: store, defaultValue: defaultValue, codec: codec)
        box = b
        return b
    }
}

/// Um property wrapper que lê e grava um valor no UserDefaults e redesenha a view quando ele muda.
@available(macOS 11.0, *)
@frozen @propertyWrapper
public struct AppStorage<Value>: DynamicProperty {
    @usableFromInline
    internal var location: UserDefaultLocation<Value>

    init(key: String, store: UserDefaults?, defaultValue: Value, codec: _MOSDefaultsCodec<Value>) {
        location = UserDefaultLocation(key: key, store: store, defaultValue: defaultValue, codec: codec)
    }

    public var wrappedValue: Value {
        get { location.resolved.value }
        nonmutating set { location.resolved.value = newValue }
    }

    public var projectedValue: Binding<Value> {
        let b = location.resolved
        return Binding(get: { b.value }, set: { b.value = $0 })
    }

    /// Registra a caixa que entrega à chave o store do `defaultAppStorage(_:)` do ambiente.
    public static func _makeProperty<V>(in buffer: inout _DynamicPropertyBuffer, container: _GraphValue<V>,
                                        fieldOffset: Int, inputs: inout _GraphInputs) {
        buffer.append(_MOSAppStorageEnvBox<Value>(environment: inputs.environment), fieldOffset: fieldOffset)
    }
}

/// Caixa do grafo de uma AppStorage: a cada atualização, passa o store do ambiente para a chave.
private struct _MOSAppStorageEnvBox<Value>: DynamicPropertyBox {
    @Attribute var environment: EnvironmentValues

    typealias Property = AppStorage<Value>

    mutating func update(property: inout Property, phase _: ViewPhase) -> Bool {
        let store = environment._mosDefaultAppStorage
        if property.location.environmentStore !== store {
            property.location.environmentStore = store
            return true
        }
        return false
    }
}

@available(macOS 11.0, *)
extension AppStorage: @unchecked Sendable where Value: Sendable {}

func _mosCodec<V>(_ read: @escaping (Any) -> V?, _ write: @escaping (V) -> Any?) -> _MOSDefaultsCodec<V> { .init(read: read, write: write) }
func _mosNumber(_ o: Any) -> NSNumber? { o as? NSNumber }

@available(macOS 11.0, *)
extension AppStorage {
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value == Bool {
        self.init(key: key, store: store, defaultValue: wrappedValue, codec: _mosCodec({ _mosNumber($0)?.boolValue }, { NSNumber(value: $0) }))
    }
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value == Int {
        self.init(key: key, store: store, defaultValue: wrappedValue, codec: _mosCodec({ _mosNumber($0)?.intValue }, { NSNumber(value: $0) }))
    }
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value == Double {
        self.init(key: key, store: store, defaultValue: wrappedValue, codec: _mosCodec({ _mosNumber($0)?.doubleValue }, { NSNumber(value: $0) }))
    }
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value == String {
        self.init(key: key, store: store, defaultValue: wrappedValue,
                  codec: _mosCodec({ ($0 as? NSString).map { $0 as String } }, { $0 as NSString }))
    }
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value == URL {
        self.init(key: key, store: store, defaultValue: wrappedValue,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { URL(string: $0 as String) } }, { $0.absoluteString as NSString }))
    }
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value == Data {
        self.init(key: key, store: store, defaultValue: wrappedValue, codec: _mosCodec({ ($0 as? NSData).map { $0 as Data } }, { $0 as NSData }))
    }
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value: RawRepresentable, Value.RawValue == Int {
        self.init(key: key, store: store, defaultValue: wrappedValue,
                  codec: _mosCodec({ _mosNumber($0).flatMap { Value(rawValue: $0.intValue) } }, { NSNumber(value: $0.rawValue) }))
    }
    public init(wrappedValue: Value, _ key: String, store: UserDefaults? = nil) where Value: RawRepresentable, Value.RawValue == String {
        self.init(key: key, store: store, defaultValue: wrappedValue,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { Value(rawValue: $0 as String) } }, { $0.rawValue as NSString }))
    }
}

@available(macOS 11.0, *)
extension AppStorage where Value: ExpressibleByNilLiteral {
    public init(_ key: String, store: UserDefaults? = nil) where Value == Bool? {
        self.init(key: key, store: store, defaultValue: nil, codec: _mosCodec({ _mosNumber($0)?.boolValue }, { $0.map { NSNumber(value: $0) } }))
    }
    public init(_ key: String, store: UserDefaults? = nil) where Value == Int? {
        self.init(key: key, store: store, defaultValue: nil, codec: _mosCodec({ _mosNumber($0)?.intValue }, { $0.map { NSNumber(value: $0) } }))
    }
    public init(_ key: String, store: UserDefaults? = nil) where Value == Double? {
        self.init(key: key, store: store, defaultValue: nil, codec: _mosCodec({ _mosNumber($0)?.doubleValue }, { $0.map { NSNumber(value: $0) } }))
    }
    public init(_ key: String, store: UserDefaults? = nil) where Value == String? {
        self.init(key: key, store: store, defaultValue: nil,
                  codec: _mosCodec({ ($0 as? NSString).map { $0 as String } }, { $0.map { $0 as NSString } }))
    }
    public init(_ key: String, store: UserDefaults? = nil) where Value == URL? {
        self.init(key: key, store: store, defaultValue: nil,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { URL(string: $0 as String) } }, { $0.map { $0.absoluteString as NSString } }))
    }
    public init(_ key: String, store: UserDefaults? = nil) where Value == Data? {
        self.init(key: key, store: store, defaultValue: nil, codec: _mosCodec({ ($0 as? NSData).map { $0 as Data } }, { $0.map { $0 as NSData } }))
    }
}

@available(macOS 11.0, *)
extension AppStorage {
    public init<R>(_ key: String, store: UserDefaults? = nil) where Value == R?, R: RawRepresentable, R.RawValue == String {
        self.init(key: key, store: store, defaultValue: nil,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { R(rawValue: $0 as String) } }, { $0.map { $0.rawValue as NSString } }))
    }
    public init<R>(_ key: String, store: UserDefaults? = nil) where Value == R?, R: RawRepresentable, R.RawValue == Int {
        self.init(key: key, store: store, defaultValue: nil,
                  codec: _mosCodec({ _mosNumber($0).flatMap { R(rawValue: $0.intValue) } }, { $0.map { NSNumber(value: $0.rawValue) } }))
    }
}

@available(macOS 11.0, *)
extension UserDefaultLocation: Equatable {}
