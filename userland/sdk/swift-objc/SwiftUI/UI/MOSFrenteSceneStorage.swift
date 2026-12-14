// mOS — SceneStorage do SwiftUI.framework, com o layout @frozen da Apple (_key, _domain, _value, _location,
// _transformBox) e os mesmos inits. O valor de cada chave vive numa caixa observável por cena: a view que lê
// `wrappedValue` é redesenhada quando ele muda. O mOS tem uma cena por janela e ainda não restaura cenas depois que o
// app reabre, então o valor dura enquanto o processo vive (na Apple ele volta com a restauração de estado).
public import Foundation
public import OpenSwiftUICore
import Observation

/// Guarda como o valor vira o que a restauração de estado gravaria (o mesmo codec do AppStorage).
@usableFromInline
internal class SceneStorageTransformBox {
    let gravar: (Any) -> Any?
    let ler: (Any) -> Any?
    init<V>(_ codec: _MOSDefaultsCodec<V>) {
        gravar = { ($0 as? V).flatMap(codec.write) }
        ler = { codec.read($0) }
    }
    @usableFromInline
    deinit {}
}

/// Caixa observável de uma chave de cena.
final class _MOSSceneStorageCaixa: Observation.Observable {
    private let registrar = ObservationRegistrar()
    private var valor: Any?
    var temValor: Bool { valor != nil }

    func ler<V>(_ padrao: V) -> V {
        registrar.access(self, keyPath: \.temValor)
        return (valor as? V) ?? padrao
    }
    func gravar<V>(_ novo: V) {
        registrar.withMutation(of: self, keyPath: \.temValor) { valor = novo }
    }

    nonisolated(unsafe) private static var caixas: [String: _MOSSceneStorageCaixa] = [:]
    static func caixa(_ chave: String) -> _MOSSceneStorageCaixa {
        if let c = caixas[chave] { return c }
        let c = _MOSSceneStorageCaixa()
        caixas[chave] = c
        return c
    }
}

/// Um property wrapper que guarda um valor por cena, para a cena voltar como estava.
@available(macOS 11.0, *)
@frozen @propertyWrapper
public struct SceneStorage<Value>: DynamicProperty {
    @usableFromInline
    internal var _key: String
    @usableFromInline
    internal var _domain: String?
    @usableFromInline
    internal var _value: Value
    @usableFromInline
    internal var _location: AnyLocation<Value>?
    @usableFromInline
    internal var _transformBox: SceneStorageTransformBox

    init(chave: String, padrao: Value, codec: _MOSDefaultsCodec<Value>) {
        _key = chave
        _domain = nil
        _value = padrao
        _location = nil
        _transformBox = SceneStorageTransformBox(codec)
    }

    private var caixa: _MOSSceneStorageCaixa { _MOSSceneStorageCaixa.caixa((_domain ?? "") + "\u{1}" + _key) }

    public var wrappedValue: Value {
        get { caixa.ler(_value) }
        nonmutating set { caixa.gravar(newValue) }
    }

    public var projectedValue: Binding<Value> {
        let c = caixa, padrao = _value
        return Binding(get: { c.ler(padrao) }, set: { c.gravar($0) })
    }

    /// O valor mora na caixa da chave, fora do grafo: não há campo a registrar no buffer.
    public static func _makeProperty<V>(in buffer: inout _DynamicPropertyBuffer, container: _GraphValue<V>,
                                        fieldOffset: Int, inputs: inout _GraphInputs) {}

    public static var _propertyStorageSize: Int? { nil }
}

@available(macOS 11.0, *)
extension SceneStorage: @unchecked Sendable where Value: Sendable {}

@available(macOS 11.0, *)
extension SceneStorage {
    public init(wrappedValue: Value, _ key: String) where Value == Bool {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec({ _mosNumber($0)?.boolValue }, { NSNumber(value: $0) }))
    }
    public init(wrappedValue: Value, _ key: String) where Value == Int {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec({ _mosNumber($0)?.intValue }, { NSNumber(value: $0) }))
    }
    public init(wrappedValue: Value, _ key: String) where Value == Double {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec({ _mosNumber($0)?.doubleValue }, { NSNumber(value: $0) }))
    }
    public init(wrappedValue: Value, _ key: String) where Value == String {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec({ ($0 as? NSString).map { $0 as String } }, { $0 as NSString }))
    }
    public init(wrappedValue: Value, _ key: String) where Value == URL {
        self.init(chave: key, padrao: wrappedValue,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { URL(string: $0 as String) } }, { $0.absoluteString as NSString }))
    }
    public init(wrappedValue: Value, _ key: String) where Value == Date {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec({ ($0 as? NSDate).map { $0 as Date } }, { $0 as NSDate }))
    }
    public init(wrappedValue: Value, _ key: String) where Value == Data {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec({ ($0 as? NSData).map { $0 as Data } }, { $0 as NSData }))
    }
    public init(wrappedValue: Value, _ key: String) where Value: RawRepresentable, Value.RawValue == Int {
        self.init(chave: key, padrao: wrappedValue,
                  codec: _mosCodec({ _mosNumber($0).flatMap { Value(rawValue: $0.intValue) } }, { NSNumber(value: $0.rawValue) }))
    }
    public init(wrappedValue: Value, _ key: String) where Value: RawRepresentable, Value.RawValue == String {
        self.init(chave: key, padrao: wrappedValue,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { Value(rawValue: $0 as String) } }, { $0.rawValue as NSString }))
    }
}

@available(macOS 11.0, *)
extension SceneStorage where Value: ExpressibleByNilLiteral {
    public init(_ key: String) where Value == Bool? {
        self.init(chave: key, padrao: nil, codec: _mosCodec({ _mosNumber($0)?.boolValue }, { $0.map { NSNumber(value: $0) } }))
    }
    public init(_ key: String) where Value == Int? {
        self.init(chave: key, padrao: nil, codec: _mosCodec({ _mosNumber($0)?.intValue }, { $0.map { NSNumber(value: $0) } }))
    }
    public init(_ key: String) where Value == Double? {
        self.init(chave: key, padrao: nil, codec: _mosCodec({ _mosNumber($0)?.doubleValue }, { $0.map { NSNumber(value: $0) } }))
    }
    public init(_ key: String) where Value == String? {
        self.init(chave: key, padrao: nil, codec: _mosCodec({ ($0 as? NSString).map { $0 as String } }, { $0.map { $0 as NSString } }))
    }
    public init(_ key: String) where Value == URL? {
        self.init(chave: key, padrao: nil,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { URL(string: $0 as String) } }, { $0.map { $0.absoluteString as NSString } }))
    }
    public init(_ key: String) where Value == Date? {
        self.init(chave: key, padrao: nil, codec: _mosCodec({ ($0 as? NSDate).map { $0 as Date } }, { $0.map { $0 as NSDate } }))
    }
    public init(_ key: String) where Value == Data? {
        self.init(chave: key, padrao: nil, codec: _mosCodec({ ($0 as? NSData).map { $0 as Data } }, { $0.map { $0 as NSData } }))
    }
}

@available(macOS 11.0, *)
extension SceneStorage {
    public init<R>(_ key: String) where Value == R?, R: RawRepresentable, R.RawValue == String {
        self.init(chave: key, padrao: nil,
                  codec: _mosCodec({ ($0 as? NSString).flatMap { R(rawValue: $0 as String) } }, { $0.map { $0.rawValue as NSString } }))
    }
    public init<R>(_ key: String) where Value == R?, R: RawRepresentable, R.RawValue == Int {
        self.init(chave: key, padrao: nil,
                  codec: _mosCodec({ _mosNumber($0).flatMap { R(rawValue: $0.intValue) } }, { $0.map { NSNumber(value: $0.rawValue) } }))
    }
}

@available(macOS 14.0, *)
extension SceneStorage {
    /// A personalização das colunas de uma tabela, guardada por cena (em memória: sem codec de restauração).
    public init<RowValue>(wrappedValue: Value = TableColumnCustomization<RowValue>(), _ key: String)
        where Value == TableColumnCustomization<RowValue>, RowValue: Identifiable {
        self.init(chave: key, padrao: wrappedValue, codec: _mosCodec({ $0 as? Value }, { $0 }))
    }
}
