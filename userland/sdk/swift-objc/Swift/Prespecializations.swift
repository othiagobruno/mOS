//===----------------------------------------------------------------------===//
// mOS: pré-especializações exportadas do libswiftCore (entra na stdlib, tools/build-libswift-real.sh).
//
// O libswiftCore do macOS exporta versões já especializadas de métodos genéricos de Array, Dictionary, Set e
// Optional para String, Any e AnyHashable (mangling "Ts5", "generic re-abstracted prespecialization"). A interface
// pública do SDK declara as funções-âncora `__specialize_*` dentro de extensões `@_specializeExtension`: um app
// compilado com -O contra o SDK pode chamar a versão especializada direto, e sem ela o app não carrega.
// O fonte aberto do Swift 6.4.2 não traz essas extensões; este arquivo as recria.
//
// As âncoras nunca são chamadas: o que importa é o `@_specialize(exported: true, target: ...)` de cada uma, que faz
// o compilador emitir a especialização da função-alvo. Assinaturas: as da interface do SDK. Pares de tipos: os
// nomes que o libswiftCore.tbd do SDK exporta (tools/sdk-cobertura.py).
//===----------------------------------------------------------------------===//

// --- Dictionary: (String, String), (String, AnyHashable), (String, Any), (AnyHashable, String), (AnyHashable, Any)

@_specializeExtension
extension Dictionary._Variant {
  @_specialize(exported: true, kind: full, target: setValue(_:forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: setValue(_:forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: setValue(_:forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: setValue(_:forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: setValue(_:forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_setValue(_: __owned Value, forKey: Key) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: removeValue(forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: removeValue(forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: removeValue(forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: removeValue(forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: removeValue(forKey:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_removeValue(forKey: Key) -> Value? { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: isUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: isUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: isUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: isUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: isUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_isUniquelyReferenced() -> Bool { Builtin.unreachable() }
}

@_specializeExtension
extension _NativeDictionary {
  @_specialize(exported: true, kind: full, target: _copyOrMoveAndResize(capacity:moveElements:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: _copyOrMoveAndResize(capacity:moveElements:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: _copyOrMoveAndResize(capacity:moveElements:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: _copyOrMoveAndResize(capacity:moveElements:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: _copyOrMoveAndResize(capacity:moveElements:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__copyOrMoveAndResize(capacity: Int, moveElements: Bool) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: copy(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: copy(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: copy(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: copy(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: copy(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_copy() { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: mutatingFind(_:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: mutatingFind(_:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: mutatingFind(_:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: mutatingFind(_:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: mutatingFind(_:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_mutatingFind(_ key: Key, isUnique: Bool) -> (bucket: _HashTable.Bucket, found: Bool) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _insert(at:key:value:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: _insert(at:key:value:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: _insert(at:key:value:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: _insert(at:key:value:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: _insert(at:key:value:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize__insert(at: _NativeDictionary<Key, Value>.Bucket, key: __owned Key, value: __owned Value) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: ensureUnique(isUnique:capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: ensureUnique(isUnique:capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: ensureUnique(isUnique:capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: ensureUnique(isUnique:capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: ensureUnique(isUnique:capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_ensureUnique(isUnique: Bool, capacity: Int) -> Bool { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: uncheckedRemove(at:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == String)
  @_specialize(exported: true, kind: full, target: uncheckedRemove(at:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == AnyHashable)
  @_specialize(exported: true, kind: full, target: uncheckedRemove(at:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == String, Value == Any)
  @_specialize(exported: true, kind: full, target: uncheckedRemove(at:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == String)
  @_specialize(exported: true, kind: full, target: uncheckedRemove(at:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Key == AnyHashable, Value == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_uncheckedRemove(at: _HashTable.Bucket, isUnique: Bool) -> (key: Key, value: Value) { Builtin.unreachable() }
}

@_specializeExtension
extension __RawDictionaryStorage {
  @_specialize(exported: true, kind: full, target: find(_:hashValue:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where T == String)
  @_specialize(exported: true, kind: full, target: find(_:hashValue:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where T == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize_find<T: Hashable>(_: T, hashValue: Int) -> (bucket: _HashTable.Bucket, found: Bool) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: find(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where T == String)
  @_specialize(exported: true, kind: full, target: find(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where T == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize_find<T: Hashable>(_: T) -> (bucket: _HashTable.Bucket, found: Bool) { Builtin.unreachable() }
}

@_specialize(exported: true, kind: full, target: _dictionaryUpCast(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where DerivedKey == String, DerivedValue == AnyHashable, BaseKey == AnyHashable, BaseValue == Any)
@_specialize(exported: true, kind: full, target: _dictionaryUpCast(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where DerivedKey == String, DerivedValue == AnyHashable, BaseKey == String, BaseValue == Any)
@available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
@usableFromInline
internal func __specialize_dictionaryUpCast<DerivedKey, DerivedValue, BaseKey, BaseValue>(
  _ source: Dictionary<DerivedKey, DerivedValue>
) -> Dictionary<BaseKey, BaseValue> { Builtin.unreachable() }

// --- Array, ContiguousArray e buffers: String e Any

@_specialize(exported: true, kind: full, target: _copyCollectionToContiguousArray(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where C == [String])
@_specialize(exported: true, kind: full, target: _copyCollectionToContiguousArray(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where C == Set<String>)
@available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
@usableFromInline
internal func __specialize_copyCollectionToContiguousArray<C: Collection>(_ source: C) -> ContiguousArray<C.Element> { Builtin.unreachable() }

@_specializeExtension
extension Array {
  @_specialize(exported: true, kind: full, target: _checkSubscript(_:wasNativeTypeChecked:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _checkSubscript(_:wasNativeTypeChecked:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize__checkSubscript(_: Int, wasNativeTypeChecked: Bool) -> _DependenceToken { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _endMutation(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _endMutation(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__endMutation() { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _createNewBuffer(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _createNewBuffer(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__createNewBuffer(bufferIsUnique: Bool, minimumCapacity: Int, growForAppend: Bool) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _makeUniqueAndReserveCapacityIfNotUnique(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _makeUniqueAndReserveCapacityIfNotUnique(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__makeUniqueAndReserveCapacityIfNotUnique() { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _appendElementAssumeUniqueAndCapacity(_:newElement:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _appendElementAssumeUniqueAndCapacity(_:newElement:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__appendElementAssumeUniqueAndCapacity(_: Int, newElement: __owned Element) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: append(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: append(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_append(_: __owned Element) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _adoptStorage(_:count:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _adoptStorage(_:count:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal static func __specialize__adoptStorage(_: __owned _ContiguousArrayStorage<Element>, count: Int) -> ([Element], UnsafeMutablePointer<Element>) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: append(contentsOf:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String, S == [String])
  @_specialize(exported: true, kind: full, target: append(contentsOf:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String, S == Set<String>)
  @_specialize(exported: true, kind: full, target: append(contentsOf:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any, S == [Any])
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_append<S: Sequence>(contentsOf: __owned S) where Element == S.Element { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _reserveCapacityImpl(minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _reserveCapacityImpl(minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__reserveCapacityImpl(minimumCapacity: Int, growForAppend: Bool) { Builtin.unreachable() }
}

@_specializeExtension
extension _ArrayBuffer {
  @_specialize(exported: true, kind: full, target: _consumeAndCreateNew(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _consumeAndCreateNew(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize__consumeAndCreateNew(bufferIsUnique: Bool, minimumCapacity: Int, growForAppend: Bool) -> _ArrayBuffer<Element> { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: isMutableAndUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: isMutableAndUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_isMutableAndUniquelyReferenced() -> Bool { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: isUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: isUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_isUniquelyReferenced() -> Bool { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: beginCOWMutation(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: beginCOWMutation(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_beginCOWMutation() -> Bool { Builtin.unreachable() }

  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal var __specialize_firstElementAddress: UnsafeMutablePointer<Element> {
    @_specialize(exported: true, kind: full, target: firstElementAddress, availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
    @_specialize(exported: true, kind: full, target: firstElementAddress, availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
    get { Builtin.unreachable() }
  }

  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal var __specialize__native: _ContiguousArrayBuffer<Element> {
    @_specialize(exported: true, kind: full, target: _native, availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
    @_specialize(exported: true, kind: full, target: _native, availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
    get { Builtin.unreachable() }
  }

  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal var __specialize_immutableCount: Int {
    @_specialize(exported: true, kind: full, target: immutableCount, availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
    @_specialize(exported: true, kind: full, target: immutableCount, availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
    get { Builtin.unreachable() }
  }
}

@_specializeExtension
extension ContiguousArray {
  @_specialize(exported: true, kind: full, target: _endMutation(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _endMutation(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__endMutation() { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _createNewBuffer(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _createNewBuffer(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__createNewBuffer(bufferIsUnique: Bool, minimumCapacity: Int, growForAppend: Bool) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _makeUniqueAndReserveCapacityIfNotUnique(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _makeUniqueAndReserveCapacityIfNotUnique(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__makeUniqueAndReserveCapacityIfNotUnique() { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _appendElementAssumeUniqueAndCapacity(_:newElement:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _appendElementAssumeUniqueAndCapacity(_:newElement:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__appendElementAssumeUniqueAndCapacity(_: Int, newElement: __owned Element) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: append(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: append(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_append(_: __owned Element) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: append(contentsOf:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String, S == [String])
  @_specialize(exported: true, kind: full, target: append(contentsOf:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String, S == Set<String>)
  @_specialize(exported: true, kind: full, target: append(contentsOf:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any, S == [Any])
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_append<S: Sequence>(contentsOf: __owned S) where Element == S.Element { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _reserveCapacityImpl(minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _reserveCapacityImpl(minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__reserveCapacityImpl(minimumCapacity: Int, growForAppend: Bool) { Builtin.unreachable() }
}

@_specializeExtension
extension _ContiguousArrayBuffer {
  @_specialize(exported: true, kind: full, target: _consumeAndCreateNew(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _consumeAndCreateNew(bufferIsUnique:minimumCapacity:growForAppend:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize__consumeAndCreateNew(bufferIsUnique: Bool, minimumCapacity: Int, growForAppend: Bool) -> _ContiguousArrayBuffer<Element> { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: isMutableAndUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: isMutableAndUniquelyReferenced(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == Any)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_isMutableAndUniquelyReferenced() -> Bool { Builtin.unreachable() }
}

// --- Set e Sequence: String e AnyHashable / [String] e Set<String>

@_specializeExtension
extension Set {
  @_specialize(exported: true, kind: full, target: contains(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: contains(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize_contains(_: Element) -> Bool { Builtin.unreachable() }
}

@_specializeExtension
extension Set._Variant {
  @_specialize(exported: true, kind: full, target: insert(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: insert(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_insert(_: __owned Element) -> (inserted: Bool, memberAfterInsert: Element) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: remove(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: remove(_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_remove(_: Element) -> Element? { Builtin.unreachable() }
}

@_specializeExtension
extension Sequence {
  @_specialize(exported: true, kind: full, target: _copyContents(initializing:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Self == [String])
  @_specialize(exported: true, kind: full, target: _copyContents(initializing:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Self == Set<String>)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal __consuming func __specialize__copyContents(initializing: UnsafeMutableBufferPointer<Self.Element>) -> (Self.Iterator, Int) { Builtin.unreachable() }
}

@_specializeExtension
extension _NativeSet {
  @_specialize(exported: true, kind: full, target: copyAndResize(capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: copyAndResize(capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_copyAndResize(capacity: Int) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: copy(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: copy(), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_copy() { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: index(after:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: index(after:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize_index(after: Set<Element>.Index) -> Set<Element>.Index { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: resize(capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: resize(capacity:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_resize(capacity: Int) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _delete(at:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _delete(at:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize__delete(at: _HashTable.Bucket) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: insertNew(_:at:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: insertNew(_:at:isUnique:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal mutating func __specialize_insertNew(_: __owned Element, at: _HashTable.Bucket, isUnique: Bool) { Builtin.unreachable() }

  @_specialize(exported: true, kind: full, target: _unsafeInsertNew(_:at:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == String)
  @_specialize(exported: true, kind: full, target: _unsafeInsertNew(_:at:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Element == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal func __specialize__unsafeInsertNew(_: __owned Element, at: _HashTable.Bucket) { Builtin.unreachable() }
}

// --- Optional ==: String e AnyHashable

@_specializeExtension
extension Optional {
  @_specialize(exported: true, kind: full, target: ==(_:_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Wrapped == String)
  @_specialize(exported: true, kind: full, target: ==(_:_:), availability: macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *; where Wrapped == AnyHashable)
  @available(macOS 12.0, iOS 15.0, watchOS 8.0, tvOS 15.0, *)
  @usableFromInline
  internal static func __specialize_equals(lhs: Wrapped?, rhs: Wrapped?) -> Bool { Builtin.unreachable() }
}

// --- _StringGuts: os acessores públicos que a stdlib do macOS 27 exporta e o fonte 6.4.2 ainda não tem

extension _StringGuts {
  public var _isSmall: Bool { return isSmall }

  /// Os 16 bytes da string pequena (inline); (0, 0) se a string não for pequena.
  public var _smallCodeUnits: (UInt64, UInt64) {
    guard isSmall else { return (0, 0) }
    return asSmall.rawBits
  }

  public var _isLargeZeroTerminatedContiguousUTF8: Bool {
    return !isSmall && isFastUTF8 && _object.isFastZeroTerminated
  }

  /// Os bytes UTF-8 de uma string grande contígua; buffer vazio nos outros casos.
  public var _largeContiguousUTF8CodeUnits: UnsafeBufferPointer<UInt8> {
    guard !isSmall && isFastUTF8 else { return UnsafeBufferPointer(start: nil, count: 0) }
    return unsafe _object.fastUTF8
  }
}

// --- Versão "próxima major" que o código @inlinable consulta em `#available` de APIs ainda não lançadas.
// 9999 faz essas verificações darem falso, o mesmo que acontece num macOS lançado.
@available(macOS 10.15, *)
@usableFromInline
internal let _availabilityNextMajorVersion: (Int, Int, Int) = (9999, 0, 0)
