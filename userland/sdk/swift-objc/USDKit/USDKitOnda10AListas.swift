// mOS — overlay Swift do USDKit, núcleo (g01): as operações de lista do Sdf (SdfListOp) — USDLayer.ListOperation<T> e
// as onze storages concretas (_Int32ListOperation, _TokenListOperation, _PathListOperation...). A semântica é a do
// SdfListOp: uma lista explícita, ou as listas prepended/appended/deleted aplicadas sobre a lista mais fraca.
// Gerado de um molde: as storages só repassam para _USDListaOp<E>.
import Foundation

/// núcleo comum das listas: o SdfListOp genérico
internal struct _USDListaOp<E: Equatable>: Equatable {
    var explicito = false
    var explicitos: [E] = []
    var prepended: [E] = []
    var appended: [E] = []
    var deleted: [E] = []

    static func explicita(_ i: [E]) -> _USDListaOp { var o = _USDListaOp(); o.explicito = true; o.explicitos = i; return o }
    static func criar(_ p: [E], _ a: [E], _ d: [E]) -> _USDListaOp {
        var o = _USDListaOp(); o.prepended = p; o.appended = a; o.deleted = d; return o
    }

    var temChaves: Bool { explicito || !prepended.isEmpty || !appended.isEmpty || !deleted.isEmpty }

    func tem(_ x: E) -> Bool {
        explicito ? explicitos.contains(x) : (prepended.contains(x) || appended.contains(x) || deleted.contains(x))
    }

    func itens(_ op: USDLayer.ListOperationType) -> [E] {
        switch op {
        case .explicit: return explicitos
        case .prepended: return prepended
        case .appended: return appended
        case .deleted: return deleted
        }
    }

    /// aplica sobre uma lista mais fraca (SdfListOp::ApplyOperations)
    func aplicar(_ base: [E]) -> [E] {
        if explicito { return explicitos }
        var r = base.filter { x in !deleted.contains(x) }
        r.removeAll { x in prepended.contains(x) }
        r = prepended + r
        r.removeAll { x in appended.contains(x) }
        r += appended
        return r
    }

    var aplicados: [E] { aplicar([]) }

    static func semRepetidos(_ i: [E]) -> Bool {
        for (k, x) in i.enumerated() where i[(k + 1)...].contains(x) { return false }
        return true
    }

    mutating func definir(_ i: [E], _ op: USDLayer.ListOperationType) throws {
        guard _USDListaOp.semRepetidos(i) else { throw _USDErro("a lista tem itens repetidos") }
        switch op {
        case .explicit: explicito = true; explicitos = i
        case .prepended: explicito = false; prepended = i
        case .appended: explicito = false; appended = i
        case .deleted: explicito = false; deleted = i
        }
    }

    mutating func limpar() { self = _USDListaOp() }
    mutating func limparExplicita() { self = _USDListaOp(); explicito = true }

    mutating func trocar(_ op: USDLayer.ListOperationType, _ ind: Int, _ n: Int, _ novos: [E]) throws {
        var l = itens(op)
        guard ind >= 0, n >= 0, ind + n <= l.count else { throw _USDErro("intervalo fora da lista") }
        l.replaceSubrange(ind..<(ind + n), with: novos)
        try definir(l, op)
    }

    /// compõe a lista mais forte por cima desta para uma operação (SdfListOp::ComposeOperations)
    mutating func compor(_ forte: _USDListaOp, _ op: USDLayer.ListOperationType) {
        if forte.explicito { self = forte; return }
        switch op {
        case .explicit:
            break
        case .prepended:
            let f = forte.prepended
            if explicito { explicitos = f + explicitos.filter { !f.contains($0) } }
            else { prepended = f + prepended.filter { !f.contains($0) } }
        case .appended:
            let f = forte.appended
            if explicito { explicitos = explicitos.filter { !f.contains($0) } + f }
            else { appended = appended.filter { !f.contains($0) } + f }
        case .deleted:
            if explicito { explicitos.removeAll { forte.deleted.contains($0) } }
            else { for x in forte.deleted where !deleted.contains(x) { deleted.append(x) } }
        }
    }
}

/// caixa de uma lista dentro de um USDValue (o nome de tipo é o do Sdf)
internal struct _USDCaixaListaOp<E: Equatable>: Equatable, @unchecked Sendable, _USDNomeTipo {
    var n: _USDListaOp<E>
    static var _mosNomeTipo: String {
        switch E.self {
        case is Int32.Type: return "SdfIntListOp"
        case is UInt32.Type: return "SdfUIntListOp"
        case is Int.Type, is Int64.Type: return "SdfInt64ListOp"
        case is UInt.Type, is UInt64.Type: return "SdfUInt64ListOp"
        case is USDToken.Type: return "SdfTokenListOp"
        case is String.Type: return "SdfStringListOp"
        case is USDLayer.Path.Type: return "SdfPathListOp"
        case is USDPrim.Reference.Type: return "SdfReferenceListOp"
        case is USDPrim.Payload.Type: return "SdfPayloadListOp"
        default: return "SdfListOp"
        }
    }
}

extension USDLayer {
    public enum ListOperationType {
        case explicit
        case deleted
        case prepended
        case appended
    }

    public protocol _ListOperationElement {
        associatedtype _Storage : USDLayer._ListOperationStorage where Self == Self._Storage.T
    }

    public protocol _ListOperationStorage<T> {
        associatedtype T
        init()
        static func createExplicit(from: [Self.T]) -> Self
        static func create(prependedItems: [Self.T], appendedItems: [Self.T], deletedItems: [Self.T]) -> Self
        var hasKeys: Bool { get }
        func has(item: Self.T) -> Bool
        var isExplicit: Bool { get }
        func items(for operation: USDLayer.ListOperationType) -> [Self.T]
        var appliedItems: [Self.T] { get }
        mutating func setItems(_ items: [Self.T], for operation: USDLayer.ListOperationType) throws
        mutating func clear()
        mutating func clearAndMakeExplicit()
        mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [Self.T]) throws
        mutating func compose(stronger: Self, for operation: USDLayer.ListOperationType)
        static func _isHolding(_ value: USDValue) -> Bool
        static func _get(_ value: USDValue) -> Self
        func _set() -> USDValue
    }

    public struct ListOperation<T> where T : USDLayer._ListOperationElement {
        internal var _s: T._Storage
        internal init(_s: T._Storage) { self._s = _s }

        public init(explicitItems: [T]) { _s = T._Storage.createExplicit(from: explicitItems) }
        public init(prependedItems: [T] = [], appendedItems: [T] = [], deletedItems: [T] = []) {
            _s = T._Storage.create(prependedItems: prependedItems, appendedItems: appendedItems, deletedItems: deletedItems)
        }
        public var hasKeys: Bool { _s.hasKeys }
        public func has(item: T) -> Bool { _s.has(item: item) }
        public var isExplicit: Bool { _s.isExplicit }
        public func items(for operation: USDLayer.ListOperationType) -> [T] { _s.items(for: operation) }
        public var appliedItems: [T] { _s.appliedItems }
        public mutating func setItems(_ items: [T], for operation: USDLayer.ListOperationType) throws {
            try _s.setItems(items, for: operation)
        }
        public mutating func clear() { _s.clear() }
        public mutating func clearAndMakeExplicit() { _s.clearAndMakeExplicit() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [T]) throws {
            try _s.replaceItems(in: operation, at: index, count: count, with: newItems)
        }
        public mutating func compose(stronger: USDLayer.ListOperation<T>, for operation: USDLayer.ListOperationType) {
            _s.compose(stronger: stronger._s, for: operation)
        }
    }
}

extension USDLayer.ListOperation : @unchecked Sendable {
}

extension USDLayer.ListOperation : USDValueProtocol {
    public static func _isHolding(_ value: USDValue) -> Bool { T._Storage._isHolding(value) }
    public static func _get(_ value: USDValue) -> USDLayer.ListOperation<T> { USDLayer.ListOperation(_s: T._Storage._get(value)) }
    public func _set() -> USDValue { _s._set() }
    public static func _makeArray() -> USDArray<USDLayer.ListOperation<T>> { USDArray(_mosElementos: []) }
    public func _appendTo(_ array: inout USDArray<USDLayer.ListOperation<T>>) { array._mosElementos.append(self) }
    public static func _getElement(from array: USDArray<USDLayer.ListOperation<T>>, at index: Int) -> USDLayer.ListOperation<T> {
        array._mosElementos[index]
    }
    public static func _arrayCount(_ array: USDArray<USDLayer.ListOperation<T>>) -> Int { array._mosElementos.count }
}

extension USDLayer.ListOperation where T == Int {
    public init(explicitItems: [Int]) { _s = USDLayer._IntListOperation.createExplicit(from: explicitItems) }
    public init(prependedItems: [Int] = [], appendedItems: [Int] = [], deletedItems: [Int] = []) {
        _s = USDLayer._IntListOperation.create(prependedItems: prependedItems, appendedItems: appendedItems, deletedItems: deletedItems)
    }
}

extension USDLayer.ListOperation where T == UInt {
    public init(explicitItems: [UInt]) { _s = USDLayer._UIntListOperation.createExplicit(from: explicitItems) }
    public init(prependedItems: [UInt] = [], appendedItems: [UInt] = [], deletedItems: [UInt] = []) {
        _s = USDLayer._UIntListOperation.create(prependedItems: prependedItems, appendedItems: appendedItems, deletedItems: deletedItems)
    }
}

/// lista composta de um tipo, lida de um USDValue de qualquer storage
internal func _usdListaOp<E: USDLayer._ListOperationElement & Equatable>(_ v: USDValue?, _: E.Type) -> _USDListaOp<E>? {
    (v?._mosCaixa as? _USDCaixaListaOp<E>)?.n
}
internal func _usdValorListaOp<E: Equatable>(_ n: _USDListaOp<E>) -> USDValue {
    USDValue(_mosCaixa: _USDCaixaListaOp(n: n))
}

extension Int32 : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._Int32ListOperation
}

extension USDLayer {
    public struct _Int32ListOperation : USDLayer._ListOperationStorage {
        public typealias T = Int32
        internal var _n = _USDListaOp<Int32>()
        public init() {}
        public static func createExplicit(from: [USDLayer._Int32ListOperation.T] = []) -> USDLayer._Int32ListOperation {
            var s = USDLayer._Int32ListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._Int32ListOperation.T] = [], appendedItems: [USDLayer._Int32ListOperation.T] = [], deletedItems: [USDLayer._Int32ListOperation.T] = []) -> USDLayer._Int32ListOperation {
            var s = USDLayer._Int32ListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._Int32ListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._Int32ListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._Int32ListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._Int32ListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._Int32ListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._Int32ListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<Int32> }
        public static func _get(_ value: USDValue) -> USDLayer._Int32ListOperation {
            var s = USDLayer._Int32ListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<Int32>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension UInt32 : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._UInt32ListOperation
}

extension USDLayer {
    public struct _UInt32ListOperation : USDLayer._ListOperationStorage {
        public typealias T = UInt32
        internal var _n = _USDListaOp<UInt32>()
        public init() {}
        public static func createExplicit(from: [USDLayer._UInt32ListOperation.T] = []) -> USDLayer._UInt32ListOperation {
            var s = USDLayer._UInt32ListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._UInt32ListOperation.T] = [], appendedItems: [USDLayer._UInt32ListOperation.T] = [], deletedItems: [USDLayer._UInt32ListOperation.T] = []) -> USDLayer._UInt32ListOperation {
            var s = USDLayer._UInt32ListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._UInt32ListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._UInt32ListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._UInt32ListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._UInt32ListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._UInt32ListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._UInt32ListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<UInt32> }
        public static func _get(_ value: USDValue) -> USDLayer._UInt32ListOperation {
            var s = USDLayer._UInt32ListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<UInt32>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension Int : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._IntListOperation
}

extension USDLayer {
    public struct _IntListOperation : USDLayer._ListOperationStorage {
        public typealias T = Int
        internal var _n = _USDListaOp<Int>()
        public init() {}
        public static func createExplicit(from: [USDLayer._IntListOperation.T] = []) -> USDLayer._IntListOperation {
            var s = USDLayer._IntListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._IntListOperation.T] = [], appendedItems: [USDLayer._IntListOperation.T] = [], deletedItems: [USDLayer._IntListOperation.T] = []) -> USDLayer._IntListOperation {
            var s = USDLayer._IntListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._IntListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._IntListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._IntListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._IntListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._IntListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._IntListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<Int> }
        public static func _get(_ value: USDValue) -> USDLayer._IntListOperation {
            var s = USDLayer._IntListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<Int>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension UInt : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._UIntListOperation
}

extension USDLayer {
    public struct _UIntListOperation : USDLayer._ListOperationStorage {
        public typealias T = UInt
        internal var _n = _USDListaOp<UInt>()
        public init() {}
        public static func createExplicit(from: [USDLayer._UIntListOperation.T] = []) -> USDLayer._UIntListOperation {
            var s = USDLayer._UIntListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._UIntListOperation.T] = [], appendedItems: [USDLayer._UIntListOperation.T] = [], deletedItems: [USDLayer._UIntListOperation.T] = []) -> USDLayer._UIntListOperation {
            var s = USDLayer._UIntListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._UIntListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._UIntListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._UIntListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._UIntListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._UIntListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._UIntListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<UInt> }
        public static func _get(_ value: USDValue) -> USDLayer._UIntListOperation {
            var s = USDLayer._UIntListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<UInt>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension Int64 : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._Int64ListOperation
}

extension USDLayer {
    public struct _Int64ListOperation : USDLayer._ListOperationStorage {
        public typealias T = Int64
        internal var _n = _USDListaOp<Int64>()
        public init() {}
        public static func createExplicit(from: [USDLayer._Int64ListOperation.T] = []) -> USDLayer._Int64ListOperation {
            var s = USDLayer._Int64ListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._Int64ListOperation.T] = [], appendedItems: [USDLayer._Int64ListOperation.T] = [], deletedItems: [USDLayer._Int64ListOperation.T] = []) -> USDLayer._Int64ListOperation {
            var s = USDLayer._Int64ListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._Int64ListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._Int64ListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._Int64ListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._Int64ListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._Int64ListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._Int64ListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<Int64> }
        public static func _get(_ value: USDValue) -> USDLayer._Int64ListOperation {
            var s = USDLayer._Int64ListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<Int64>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension UInt64 : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._UInt64ListOperation
}

extension USDLayer {
    public struct _UInt64ListOperation : USDLayer._ListOperationStorage {
        public typealias T = UInt64
        internal var _n = _USDListaOp<UInt64>()
        public init() {}
        public static func createExplicit(from: [USDLayer._UInt64ListOperation.T] = []) -> USDLayer._UInt64ListOperation {
            var s = USDLayer._UInt64ListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._UInt64ListOperation.T] = [], appendedItems: [USDLayer._UInt64ListOperation.T] = [], deletedItems: [USDLayer._UInt64ListOperation.T] = []) -> USDLayer._UInt64ListOperation {
            var s = USDLayer._UInt64ListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._UInt64ListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._UInt64ListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._UInt64ListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._UInt64ListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._UInt64ListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._UInt64ListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<UInt64> }
        public static func _get(_ value: USDValue) -> USDLayer._UInt64ListOperation {
            var s = USDLayer._UInt64ListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<UInt64>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension USDToken : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._TokenListOperation
}

extension USDLayer {
    public struct _TokenListOperation : USDLayer._ListOperationStorage {
        public typealias T = USDToken
        internal var _n = _USDListaOp<USDToken>()
        public init() {}
        public static func createExplicit(from: [USDLayer._TokenListOperation.T] = []) -> USDLayer._TokenListOperation {
            var s = USDLayer._TokenListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._TokenListOperation.T] = [], appendedItems: [USDLayer._TokenListOperation.T] = [], deletedItems: [USDLayer._TokenListOperation.T] = []) -> USDLayer._TokenListOperation {
            var s = USDLayer._TokenListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._TokenListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._TokenListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._TokenListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._TokenListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._TokenListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._TokenListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<USDToken> }
        public static func _get(_ value: USDValue) -> USDLayer._TokenListOperation {
            var s = USDLayer._TokenListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<USDToken>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension String : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._StringListOperation
}

extension USDLayer {
    public struct _StringListOperation : USDLayer._ListOperationStorage {
        public typealias T = String
        internal var _n = _USDListaOp<String>()
        public init() {}
        public static func createExplicit(from: [USDLayer._StringListOperation.T] = []) -> USDLayer._StringListOperation {
            var s = USDLayer._StringListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._StringListOperation.T] = [], appendedItems: [USDLayer._StringListOperation.T] = [], deletedItems: [USDLayer._StringListOperation.T] = []) -> USDLayer._StringListOperation {
            var s = USDLayer._StringListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._StringListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._StringListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._StringListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._StringListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._StringListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._StringListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<String> }
        public static func _get(_ value: USDValue) -> USDLayer._StringListOperation {
            var s = USDLayer._StringListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<String>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension USDLayer.Path : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._PathListOperation
}

extension USDLayer {
    public struct _PathListOperation : USDLayer._ListOperationStorage {
        public typealias T = USDLayer.Path
        internal var _n = _USDListaOp<USDLayer.Path>()
        public init() {}
        public static func createExplicit(from: [USDLayer._PathListOperation.T] = []) -> USDLayer._PathListOperation {
            var s = USDLayer._PathListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._PathListOperation.T] = [], appendedItems: [USDLayer._PathListOperation.T] = [], deletedItems: [USDLayer._PathListOperation.T] = []) -> USDLayer._PathListOperation {
            var s = USDLayer._PathListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._PathListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._PathListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._PathListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._PathListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._PathListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._PathListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<USDLayer.Path> }
        public static func _get(_ value: USDValue) -> USDLayer._PathListOperation {
            var s = USDLayer._PathListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<USDLayer.Path>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension USDPrim.Reference : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._ReferenceListOperation
}

extension USDLayer {
    public struct _ReferenceListOperation : USDLayer._ListOperationStorage {
        public typealias T = USDPrim.Reference
        internal var _n = _USDListaOp<USDPrim.Reference>()
        public init() {}
        public static func createExplicit(from: [USDLayer._ReferenceListOperation.T] = []) -> USDLayer._ReferenceListOperation {
            var s = USDLayer._ReferenceListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._ReferenceListOperation.T] = [], appendedItems: [USDLayer._ReferenceListOperation.T] = [], deletedItems: [USDLayer._ReferenceListOperation.T] = []) -> USDLayer._ReferenceListOperation {
            var s = USDLayer._ReferenceListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._ReferenceListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._ReferenceListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._ReferenceListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._ReferenceListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._ReferenceListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._ReferenceListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<USDPrim.Reference> }
        public static func _get(_ value: USDValue) -> USDLayer._ReferenceListOperation {
            var s = USDLayer._ReferenceListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<USDPrim.Reference>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}

extension USDPrim.Payload : USDLayer._ListOperationElement {
    public typealias _Storage = USDLayer._PayloadListOperation
}

extension USDLayer {
    public struct _PayloadListOperation : USDLayer._ListOperationStorage {
        public typealias T = USDPrim.Payload
        internal var _n = _USDListaOp<USDPrim.Payload>()
        public init() {}
        public static func createExplicit(from: [USDLayer._PayloadListOperation.T] = []) -> USDLayer._PayloadListOperation {
            var s = USDLayer._PayloadListOperation(); s._n = .explicita(from); return s
        }
        public static func create(prependedItems: [USDLayer._PayloadListOperation.T] = [], appendedItems: [USDLayer._PayloadListOperation.T] = [], deletedItems: [USDLayer._PayloadListOperation.T] = []) -> USDLayer._PayloadListOperation {
            var s = USDLayer._PayloadListOperation(); s._n = .criar(prependedItems, appendedItems, deletedItems); return s
        }
        public var hasKeys: Bool { _n.temChaves }
        public func has(item: USDLayer._PayloadListOperation.T) -> Bool { _n.tem(item) }
        public var isExplicit: Bool { _n.explicito }
        public func items(for operation: USDLayer.ListOperationType) -> [USDLayer._PayloadListOperation.T] { _n.itens(operation) }
        public mutating func setItems(_ items: [USDLayer._PayloadListOperation.T], for operation: USDLayer.ListOperationType) throws {
            try _n.definir(items, operation)
        }
        public var appliedItems: [USDLayer._PayloadListOperation.T] { _n.aplicados }
        public mutating func clear() { _n.limpar() }
        public mutating func clearAndMakeExplicit() { _n.limparExplicita() }
        public mutating func replaceItems(in operation: USDLayer.ListOperationType, at index: Int, count: Int, with newItems: [USDLayer._PayloadListOperation.T]) throws {
            try _n.trocar(operation, index, count, newItems)
        }
        public mutating func compose(stronger: USDLayer._PayloadListOperation, for operation: USDLayer.ListOperationType) {
            _n.compor(stronger._n, operation)
        }
        public static func _isHolding(_ value: USDValue) -> Bool { value._mosCaixa is _USDCaixaListaOp<USDPrim.Payload> }
        public static func _get(_ value: USDValue) -> USDLayer._PayloadListOperation {
            var s = USDLayer._PayloadListOperation(); s._n = (value._mosCaixa as? _USDCaixaListaOp<USDPrim.Payload>)?.n ?? _USDListaOp(); return s
        }
        public func _set() -> USDValue { _usdValorListaOp(_n) }
    }
}
