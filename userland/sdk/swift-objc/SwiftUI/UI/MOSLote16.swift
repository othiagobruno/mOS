// mOS — lote 16 do SwiftUI: SensoryFeedback de seleção, toque e soltura (macOS 26) e o FocusedObject, com as
// assinaturas do x86_64-apple-macos.swiftinterface.
//  - SensoryFeedback.selection/press/release viram os retornos táteis que o Mac tem: seleção vira .selection, toque
//    vira .alignment e soltura vira .levelChange (os três padrões do NSHapticFeedbackManager).
//  - FocusedObject lê o objeto que a view com foco (ou a cena, com focusedSceneObject) publica. A chave é o próprio
//    tipo do objeto, como na Apple (ObservableObject.focusedValueKey). O layout segue o @frozen do SDK
//    (_store, depois _seed), porque o wrappedValue é @inlinable e o app lê o _store direto. A view se atualiza
//    quando muda o foco ou o objeto publicado; uma mudança dentro do objeto (objectWillChange) ainda não a atualiza.
public import Foundation
public import Combine
import OpenAttributeGraphShims
public import OpenSwiftUICore

// MARK: - SensoryFeedback

@available(macOS 26.0, *)
extension SensoryFeedback {
    public static func selection(_ feedback: SensoryFeedback.SelectionFeedback) -> SensoryFeedback { .selection }
    public static func press(_ feedback: SensoryFeedback.PressFeedback) -> SensoryFeedback { .alignment }
    public static func release(_ feedback: SensoryFeedback.ReleaseFeedback) -> SensoryFeedback { .levelChange }

    public struct SelectionFeedback: Sendable, Equatable, Hashable {
        let codigo: Int
        public static let maximum = SelectionFeedback(codigo: 0)
        public static let minimum = SelectionFeedback(codigo: 1)
        public static let on = SelectionFeedback(codigo: 2)
        public static let off = SelectionFeedback(codigo: 3)
        public static func == (a: SelectionFeedback, b: SelectionFeedback) -> Bool { a.codigo == b.codigo }
        public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
    }

    public struct PressFeedback: Sendable, Equatable, Hashable {
        let codigo: Int
        public static let button = PressFeedback(codigo: 0)
        public static let buttonIconOnly = PressFeedback(codigo: 1)
        public static let slider = PressFeedback(codigo: 2)
        public static let toggle = PressFeedback(codigo: 3)
        public static let tab = PressFeedback(codigo: 4)
        public static func == (a: PressFeedback, b: PressFeedback) -> Bool { a.codigo == b.codigo }
        public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
    }

    public struct ReleaseFeedback: Sendable, Equatable, Hashable {
        let codigo: Int
        public static let slider = ReleaseFeedback(codigo: 0)
        public static func == (a: ReleaseFeedback, b: ReleaseFeedback) -> Bool { a.codigo == b.codigo }
        public func hash(into hasher: inout Hasher) { hasher.combine(codigo) }
    }
}

// MARK: - FocusedObject

/// A chave de FocusedValues de um tipo de objeto: um tipo, uma chave.
struct _MOSChaveObjetoFocado<T>: FocusedValueKey {
    typealias Value = T
}

/// Argumento Hashable para o subscript do key path (um metatipo não é Hashable).
struct _MOSTipoFocado<T>: Hashable {
    static func == (a: Self, b: Self) -> Bool { true }
    func hash(into hasher: inout Hasher) {}
}

extension FocusedValues {
    subscript<T>(_mosObjeto tipo: _MOSTipoFocado<T>) -> T? {
        get { self[_MOSChaveObjetoFocado<T>.self] }
        set { self[_MOSChaveObjetoFocado<T>.self] = newValue }
    }
}

@available(macOS 13.0, *)
extension ObservableObject {
    @usableFromInline
    static var focusedValueKey: WritableKeyPath<FocusedValues, Self?> { \FocusedValues.[_mosObjeto: _MOSTipoFocado<Self>()] }
}

@available(macOS 13.0, *)
@frozen @propertyWrapper
public struct FocusedObject<ObjectType>: DynamicProperty where ObjectType: ObservableObject {
    @dynamicMemberLookup @frozen
    public struct Wrapper {
        let root: ObjectType
        public subscript<T>(dynamicMember keyPath: ReferenceWritableKeyPath<ObjectType, T>) -> Binding<T> {
            let r = root
            return Binding(get: { r[keyPath: keyPath] }, set: { r[keyPath: keyPath] = $0 })
        }
    }

    @usableFromInline var _store: ObjectType?
    @usableFromInline var _seed: Int = 0

    @inlinable public var wrappedValue: ObjectType? { _store }

    public var projectedValue: FocusedObject<ObjectType>.Wrapper? { _store.map { Wrapper(root: $0) } }

    public static var _propertyBehaviors: UInt32 { 0 }

    public init() {}

    public static func _makeProperty<V>(in buffer: inout _DynamicPropertyBuffer, container: _GraphValue<V>,
                                        fieldOffset: Int, inputs: inout _GraphInputs) {
        let box = _MOSFocusedObjectBox<ObjectType>(environment: inputs.environment,
                                                   focusedValues: inputs[FocusedValuesInputKey.self])
        buffer.append(box, fieldOffset: fieldOffset)
    }

    @available(macOS 27.0, *)
    public static var _propertyStorageSize: Int? { nil }
}

private struct _MOSFocusedObjectBox<ObjectType: ObservableObject>: DynamicPropertyBox {
    @Attribute var environment: EnvironmentValues
    @OptionalAttribute var focusedValues: FocusedValues?
    var objeto: ObjectType?

    typealias Property = FocusedObject<ObjectType>

    mutating func update(property: inout Property, phase _: ViewPhase) -> Bool {
        let (valores, mudou) = $focusedValues?.changedValue() ?? (.init(), false)
        let (_, ambiente) = $environment.changedValue()
        var trocou = false
        if mudou || ambiente || property._store == nil {
            let novo = valores[_MOSChaveObjetoFocado<ObjectType>.self]
            trocou = novo !== objeto
            objeto = novo
        }
        if trocou { property._seed &+= 1 }
        property._store = objeto
        return trocou
    }
}

@available(macOS 13.0, *)
extension View {
    @inlinable nonisolated public func focusedObject<T>(_ object: T) -> some View where T: ObservableObject {
        focusedValue(T.focusedValueKey, object)
    }
    @inlinable nonisolated public func focusedObject<T>(_ object: T?) -> some View where T: ObservableObject {
        focusedValue(T.focusedValueKey, object)
    }
    @inlinable nonisolated public func focusedSceneObject<T>(_ object: T) -> some View where T: ObservableObject {
        focusedSceneValue(T.focusedValueKey, object)
    }
    @inlinable nonisolated public func focusedSceneObject<T>(_ object: T?) -> some View where T: ObservableObject {
        focusedSceneValue(T.focusedValueKey, object)
    }
}
