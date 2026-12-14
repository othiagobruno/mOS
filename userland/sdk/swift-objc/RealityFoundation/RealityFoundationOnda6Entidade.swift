// mOS — RealityFoundation: Entity e a hierarquia (filhos, pai, cena), o conjunto de componentes, as transformações
// relativas (HasTransform), a sincronização local, Scene com as âncoras, AnchoringComponent e AnchorEntity.
// Tudo em memória: a entidade guarda a lista de componentes por tipo e a árvore de filhos; as matrizes de mundo saem
// da cadeia de Transform dos pais. Sem ARKit no Mac, só as âncoras de mundo e de câmera ficam ancoradas (isAnchored),
// como no RealityKit do macOS fora de uma sessão AR. Assinaturas do .swiftinterface do SDK.
import Foundation
import Darwin
import simd
import CoreGraphics

internal let _rkTravaIDs = _RKTrava()
nonisolated(unsafe) internal var _rkProximoID: UInt64 = 1

internal func _rkNovoID() -> UInt64 {
    _rkTravaIDs.com { () -> UInt64 in
        let v = _rkProximoID
        _rkProximoID &+= 1
        return v
    }
}

internal let _rkIdentidade4 = simd_float4x4(diagonal: SIMD4<Float>(repeating: 1))

internal func _rkAplicarPonto(_ m: simd_float4x4, _ p: SIMD3<Float>) -> SIMD3<Float> {
    let r = m * SIMD4<Float>(p.x, p.y, p.z, 1)
    let w: Float = r.w == 0 ? 1 : r.w
    return SIMD3<Float>(r.x / w, r.y / w, r.z / w)
}

internal func _rkAplicarVetor(_ m: simd_float4x4, _ v: SIMD3<Float>) -> SIMD3<Float> {
    let r = m * SIMD4<Float>(v.x, v.y, v.z, 0)
    return SIMD3<Float>(r.x, r.y, r.z)
}

// MARK: - Entity

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency open class Entity: HasHierarchy, HasSynchronization, HasTransform, Sendable {
    nonisolated internal let _rkID: UInt64
    internal var _rkNome: String = ""
    internal var _rkHabilitada: Bool = true
    internal weak var _rkPai: Entity?
    internal var _rkFilhos: [Entity] = []
    internal var _rkComponentes: [any Component] = []
    /// a cena, só nas entidades de topo (as âncoras da cena)
    internal weak var _rkCena: Scene?

    public var __coreEntity: __EntityRef { __EntityRef(_nucleo: self) }

    public var components: Entity.ComponentSet {
        get { ComponentSet(_entidade: self) }
        set {
            if newValue._entidade !== self { _rkComponentes = newValue._entidade._rkComponentes }
        }
    }

    public var scene: Scene? { _rkRaiz._rkCena }

    public var name: String {
        get { _rkNome }
        set { _rkNome = newValue }
    }

    public var __boundingBox: __AABBRef { __AABBRef(_nucleo: visualBounds(recursive: true, relativeTo: nil, excludeInactive: false)) }

    public func __findAssetDependencies(_ closure: (__AssetRef) -> Void) {
        for c in _rkComponentes {
            if let modelo = c as? ModelComponent {
                closure(__AssetRef(_nucleo: modelo.mesh))
                for material in modelo.materials { closure(material.__resource.__coreAsset) }
            } else if let colisao = c as? CollisionComponent {
                for forma in colisao.shapes { closure(__AssetRef(_nucleo: forma)) }
            }
        }
        for f in _rkFilhos { f.__findAssetDependencies(closure) }
    }

    /// ativa = numa cena e habilitada até a raiz
    public var isActive: Bool { scene != nil && isEnabledInHierarchy }

    public var isAnchored: Bool {
        var e: Entity? = self
        while let x = e {
            if let a = x._rkLer(AnchoringComponent.self) {
                // sem rastreamento AR no Mac, só mundo e câmera têm onde se prender
                switch a.target {
                case .world, .camera: return true
                default: return false
                }
            }
            e = x._rkPai
        }
        return false
    }

    public var isEnabled: Bool {
        get { _rkHabilitada }
        set { _rkHabilitada = newValue }
    }

    public var isEnabledInHierarchy: Bool {
        var e: Entity? = self
        while let x = e {
            if !x._rkHabilitada { return false }
            e = x._rkPai
        }
        return true
    }

    public static var __disableUpdateInteractionEntities: [Entity]? = nil

    open var __accessibilityElements: [Any]? {
        // sem AccessibilityComponent nas entidades deste módulo, a entidade não expõe elementos de acessibilidade
        return nil
    }

    public required init() {
        _rkID = _rkNovoID()
        _rkComponentes = [Transform(), SynchronizationComponent()]
    }

    @usableFromInline
    internal init(_coreEntity: __EntityRef) {
        _rkID = _rkNovoID()
        if let origem = _coreEntity._nucleo as? Entity {
            _rkNome = origem._rkNome
            _rkHabilitada = origem._rkHabilitada
            _rkComponentes = origem._rkComponentes
        } else {
            _rkComponentes = [Transform(), SynchronizationComponent()]
        }
    }

    public static func __testInit() -> Entity { Entity() }

    /// gancho para as subclasses; a Entity em si não tem estado extra a copiar
    open func didClone(from source: Entity) {}

    public func findEntity(named name: String) -> Entity? {
        if _rkNome == name { return self }
        for f in _rkFilhos {
            if let e = f.findEntity(named: name) { return e }
        }
        return nil
    }

    // MARK: armazenamento dos componentes

    internal func _rkIndice(_ tipo: any Component.Type) -> Int? {
        let alvo = ObjectIdentifier(tipo)
        return _rkComponentes.firstIndex { ObjectIdentifier(type(of: $0)) == alvo }
    }

    internal func _rkLer<T: Component>(_ tipo: T.Type) -> T? {
        guard let i = _rkIndice(T.self) else { return nil }
        return _rkComponentes[i] as? T
    }

    internal func _rkLerDinamico(_ tipo: any Component.Type) -> (any Component)? {
        guard let i = _rkIndice(tipo) else { return nil }
        return _rkComponentes[i]
    }

    internal func _rkGravarDinamico(_ valor: any Component) {
        if let i = _rkIndice(type(of: valor)) { _rkComponentes[i] = valor } else { _rkComponentes.append(valor) }
    }

    internal func _rkGravar<T: Component>(_ tipo: T.Type, _ valor: T?) {
        if let v = valor { _rkGravarDinamico(v) } else { _rkRemover(T.self) }
    }

    internal func _rkRemover(_ tipo: any Component.Type) {
        if let i = _rkIndice(tipo) { _rkComponentes.remove(at: i) }
    }

    // MARK: árvore e matrizes

    internal var _rkRaiz: Entity {
        var e = self
        while let p = e._rkPai { e = p }
        return e
    }

    internal var _rkTransformLocal: Transform {
        get { _rkLer(Transform.self) ?? Transform() }
        set { _rkGravarDinamico(newValue) }
    }

    internal func _rkMatrizMundo() -> simd_float4x4 {
        var m = _rkTransformLocal.matrix
        var p = _rkPai
        while let x = p {
            m = x._rkTransformLocal.matrix * m
            p = x._rkPai
        }
        return m
    }

    internal func _rkDefinirMatrizMundo(_ m: simd_float4x4) {
        let paiMundo = _rkPai?._rkMatrizMundo() ?? _rkIdentidade4
        _rkTransformLocal = Transform(matrix: paiMundo.inverse * m)
    }

    internal func _rkMatriz(relativaA ref: Entity?) -> simd_float4x4 {
        let mundo = _rkMatrizMundo()
        guard let r = ref else { return mundo }
        return r._rkMatrizMundo().inverse * mundo
    }

    internal func _rkDefinirMatriz(_ m: simd_float4x4, relativaA ref: Entity?) {
        if let r = ref { _rkDefinirMatrizMundo(r._rkMatrizMundo() * m) } else { _rkDefinirMatrizMundo(m) }
    }

    internal func _rkInserirFilho(_ filho: Entity, em indice: Int?, preservar: Bool) {
        if filho === self { return }
        // impede ciclo: o novo filho não pode ser ancestral de self
        var a: Entity? = self
        while let x = a {
            if x === filho { return }
            a = x._rkPai
        }
        let mundo: simd_float4x4? = preservar ? filho._rkMatrizMundo() : nil
        if let antigo = filho._rkPai {
            antigo._rkFilhos.removeAll { $0 === filho }
        } else if let cena = filho._rkCena {
            cena._rkAncoras.removeAll { $0 === filho }
            filho._rkCena = nil
        }
        var i = indice ?? _rkFilhos.count
        if i > _rkFilhos.count { i = _rkFilhos.count }
        if i < 0 { i = 0 }
        _rkFilhos.insert(filho, at: i)
        filho._rkPai = self
        if let m = mundo { filho._rkDefinirMatrizMundo(m) }
    }

    internal func _rkRemoverFilho(_ filho: Entity, preservar: Bool) {
        guard let i = _rkFilhos.firstIndex(where: { $0 === filho }) else { return }
        let mundo: simd_float4x4? = preservar ? filho._rkMatrizMundo() : nil
        _rkFilhos.remove(at: i)
        filho._rkPai = nil
        if let m = mundo { filho._rkDefinirMatrizMundo(m) }
    }

    internal func _rkSubstituirFilhos(_ novos: [Entity], preservar: Bool) {
        for f in _rkFilhos { _rkRemoverFilho(f, preservar: preservar) }
        for f in novos { _rkInserirFilho(f, em: nil, preservar: preservar) }
    }

    internal func _rkAcumularLimites(recursivo: Bool, ref: Entity?, excluirInativos: Bool, em caixa: inout BoundingBox) {
        if excluirInativos && !isEnabledInHierarchy { return }
        if let modelo = _rkLer(ModelComponent.self) {
            caixa.formUnion(modelo.mesh.bounds.transformed(by: _rkMatriz(relativaA: ref)))
        }
        if recursivo {
            for f in _rkFilhos { f._rkAcumularLimites(recursivo: true, ref: ref, excluirInativos: excluirInativos, em: &caixa) }
        }
    }

    internal func _rkProcurar(id: UInt64) -> Entity? {
        if _rkID == id { return self }
        for f in _rkFilhos {
            if let e = f._rkProcurar(id: id) { return e }
        }
        return nil
    }

    internal func _rkClonar(recursive: Bool) -> Self {
        let copia = type(of: self).init()
        copia._rkNome = _rkNome
        copia._rkHabilitada = _rkHabilitada
        copia._rkComponentes = _rkComponentes
        if recursive {
            for f in _rkFilhos {
                let fc = f._rkClonar(recursive: true)
                fc._rkPai = copia
                copia._rkFilhos.append(fc)
            }
        }
        copia.didClone(from: self)
        return copia
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity: Hashable {
    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
    nonisolated public static func == (lhs: Entity, rhs: Entity) -> Bool { lhs === rhs }
    nonisolated public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity: Identifiable {
    nonisolated public var id: UInt64 { _rkID }
    public typealias ID = UInt64
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    public static func __fromCore(_ coreEntity: __EntityRef) -> Entity { coreEntity.__as(Entity.self) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    public func clone(recursive: Bool) -> Self { _rkClonar(recursive: recursive) }
    public func __clone(recursive: Bool, remapInteractionIdentifiers: Bool) -> Self {
        // as interações (Reality Composer) não existem neste módulo: não há identificadores a remapear
        _rkClonar(recursive: recursive)
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity: EventSource {}

extension Entity {
    @available(macOS 10.15, *)
    public enum ForwardDirection {
        case negativeZ
        case positiveZ
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    public var anchor: (any HasAnchoring)? {
        var e: Entity? = self
        while let x = e {
            if let a = x as? any HasAnchoring { return a }
            e = x._rkPai
        }
        return nil
    }
}

// MARK: - ComponentSet

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    @MainActor @preconcurrency public struct ComponentSet {
        internal let _entidade: Entity

        internal init(_entidade: Entity) { self._entidade = _entidade }

        public var entity: Entity { _entidade }

        public subscript<T>(componentType: T.Type) -> T? where T: Component {
            get { _entidade._rkLer(T.self) }
            set { _entidade._rkGravar(T.self, newValue) }
            _modify {
                var v = _entidade._rkLer(T.self)
                yield &v
                _entidade._rkGravar(T.self, v)
            }
        }

        @_disfavoredOverload public subscript(componentType: any Component.Type) -> (any Component)? {
            get { _entidade._rkLerDinamico(componentType) }
            set {
                if let v = newValue { _entidade._rkGravarDinamico(v) } else { _entidade._rkRemover(componentType) }
            }
            _modify {
                var v = _entidade._rkLerDinamico(componentType)
                yield &v
                if let n = v { _entidade._rkGravarDinamico(n) } else { _entidade._rkRemover(componentType) }
            }
        }

        public func set<T>(_ component: T) where T: Component { _entidade._rkGravarDinamico(component) }

        public func set(_ components: [any Component]) {
            for c in components { _entidade._rkGravarDinamico(c) }
        }

        public func has(_ componentType: any Component.Type) -> Bool { _entidade._rkIndice(componentType) != nil }

        public func remove(_ componentType: any Component.Type) { _entidade._rkRemover(componentType) }

        public func removeAll() { _entidade._rkComponentes.removeAll() }

        public var count: Int { _entidade._rkComponentes.count }
    }
}

@available(macOS 10.15, *)
extension Entity.ComponentSet {
    // no SDK esta é a versão @inlinable do subscript sem rótulo (nome de ABI "optimized"); os apps a chamam pelo nome
    public subscript<T>(optimized componentType: T.Type) -> T? where T: Component {
        get { load(T.self) }
        set { store(T.self, newValue: newValue) }
        _modify {
            var wrappedComponent: T? = borrow(T.self)
            yield &wrappedComponent
            restore(T.self, newValue: wrappedComponent)
        }
    }

    public subscript<T>(withoutAnimation withoutAnimation: T.Type) -> T? where T: Component {
        _read { yield load(T.self) }
        set { store(T.self, newValue: newValue) }
        _modify {
            var wrappedComponent: T? = borrow(T.self)
            yield &wrappedComponent
            restore(T.self, newValue: wrappedComponent)
        }
    }

    @usableFromInline
    internal borrowing func load<T>(_ componentType: T.Type) -> T? where T: Component { _entidade._rkLer(T.self) }

    @usableFromInline
    internal borrowing func store<T>(_ componentType: T.Type, newValue: T?) where T: Component { _entidade._rkGravar(T.self, newValue) }

    @usableFromInline
    internal borrowing func borrow<T>(_ componentType: T.Type) -> T? where T: Component { _entidade._rkLer(T.self) }

    @usableFromInline
    internal borrowing func restore<T>(_ componentType: T.Type, newValue: T?) where T: Component { _entidade._rkGravar(T.self, newValue) }
}

@available(macOS 10.15, *)
extension Entity {
    @usableFromInline
    internal borrowing func load<T>(_ componentType: T.Type) -> T? where T: Component { _rkLer(T.self) }

    @usableFromInline
    internal borrowing func store<T>(_ componentType: T.Type, newValue: T?) where T: Component { _rkGravar(T.self, newValue) }

    @usableFromInline
    internal borrowing func borrow<T>(_ componentType: T.Type) -> T? where T: Component { _rkLer(T.self) }

    @usableFromInline
    internal borrowing func restore<T>(_ componentType: T.Type, newValue: T?) where T: Component { _rkGravar(T.self, newValue) }
}

@available(macOS 10.15, *)
extension Entity.ComponentSet: Sequence {
    public __consuming func makeIterator() -> Entity.ComponentSet.Iterator {
        Iterator(_itens: _entidade._rkComponentes)
    }

    public struct Iterator: IteratorProtocol {
        internal let _itens: [any Component]
        internal var _posicao: Int = 0

        internal init(_itens: [any Component]) { self._itens = _itens }

        public mutating func next() -> (any Component)? {
            guard _posicao < _itens.count else { return nil }
            let c = _itens[_posicao]
            _posicao += 1
            return c
        }

        public typealias Element = any Component
    }
}

@available(macOS 10.15, *)
extension Entity.ComponentSet: Collection {
    public typealias Element = any Component

    public struct Index: Comparable, Sendable {
        internal let _posicao: Int
        internal init(_posicao: Int) { self._posicao = _posicao }
        public static func < (lhs: Entity.ComponentSet.Index, rhs: Entity.ComponentSet.Index) -> Bool { lhs._posicao < rhs._posicao }
        public static func == (a: Entity.ComponentSet.Index, b: Entity.ComponentSet.Index) -> Bool { a._posicao == b._posicao }
    }

    public var startIndex: Entity.ComponentSet.Index { Index(_posicao: 0) }

    public var endIndex: Entity.ComponentSet.Index { Index(_posicao: _entidade._rkComponentes.count) }

    public var isEmpty: Bool { _entidade._rkComponentes.isEmpty }

    public func index(after index: Entity.ComponentSet.Index) -> Entity.ComponentSet.Index { Index(_posicao: index._posicao + 1) }

    public func formIndex(after i: inout Entity.ComponentSet.Index) { i = Index(_posicao: i._posicao + 1) }

    public func distance(from start: Entity.ComponentSet.Index, to end: Entity.ComponentSet.Index) -> Int { end._posicao - start._posicao }

    public subscript(position: Entity.ComponentSet.Index) -> any Component { _entidade._rkComponentes[position._posicao] }

    public struct Indices: Collection, Sendable {
        public typealias Index = Entity.ComponentSet.Index
        public typealias Element = Entity.ComponentSet.Index
        public typealias Indices = Entity.ComponentSet.Indices
        public typealias SubSequence = Entity.ComponentSet.Indices

        internal let _inicio: Entity.ComponentSet.Index
        internal let _fim: Entity.ComponentSet.Index

        internal init(_inicio: Entity.ComponentSet.Index, _fim: Entity.ComponentSet.Index) {
            self._inicio = _inicio
            self._fim = _fim
        }

        public var startIndex: Entity.ComponentSet.Indices.Index { _inicio }

        public var endIndex: Entity.ComponentSet.Indices.Index { _fim }

        public func index(after i: Entity.ComponentSet.Indices.Index) -> Entity.ComponentSet.Indices.Index {
            Entity.ComponentSet.Index(_posicao: i._posicao + 1)
        }

        public func formIndex(after i: inout Entity.ComponentSet.Indices.Index) {
            i = Entity.ComponentSet.Index(_posicao: i._posicao + 1)
        }

        @inlinable public subscript(position: Entity.ComponentSet.Indices.Index) -> Entity.ComponentSet.Indices.Index {
            get { position }
        }

        public func distance(from start: Entity.ComponentSet.Indices.Index, to end: Entity.ComponentSet.Indices.Index) -> Int {
            end._posicao - start._posicao
        }

        public subscript(bounds: Range<Entity.ComponentSet.Indices.Index>) -> Entity.ComponentSet.Indices {
            Entity.ComponentSet.Indices(_inicio: bounds.lowerBound, _fim: bounds.upperBound)
        }

        @inlinable public var indices: Entity.ComponentSet.Indices {
            get { self }
        }

        public typealias Iterator = IndexingIterator<Entity.ComponentSet.Indices>
    }

    public var indices: Entity.ComponentSet.Indices { Indices(_inicio: startIndex, _fim: endIndex) }

    public typealias SubSequence = Slice<Entity.ComponentSet>
}

@available(macOS 10.15, *)
extension Entity.ComponentSet.Indices: BidirectionalCollection {
    public func index(before i: Entity.ComponentSet.Indices.Index) -> Entity.ComponentSet.Indices.Index {
        Entity.ComponentSet.Index(_posicao: i._posicao - 1)
    }
}

@available(macOS 10.15, *)
extension Entity.ComponentSet: BidirectionalCollection {
    public func index(before index: Entity.ComponentSet.Index) -> Entity.ComponentSet.Index { Index(_posicao: index._posicao - 1) }
}

// MARK: - ChildCollection

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity {
    @MainActor @preconcurrency public struct ChildCollection: Collection {
        public typealias Element = Entity
        public typealias Index = Int
        public typealias Indices = DefaultIndices<Entity.ChildCollection>
        public typealias Iterator = Entity.ChildCollection.IndexingIterator<Entity.ChildCollection>
        public typealias SubSequence = Slice<Entity.ChildCollection>

        internal let _pai: Entity

        internal init(_pai: Entity) { self._pai = _pai }

        public __consuming func makeIterator() -> Entity.ChildCollection.Iterator {
            Entity.ChildCollection.IndexingIterator(_elements: self)
        }

        public var startIndex: Int { 0 }

        public var endIndex: Int { _pai._rkFilhos.count }

        public func index(after i: Int) -> Int { i + 1 }

        public subscript(index: Int) -> Entity {
            get { _pai._rkFilhos[index] }
            set {
                let antigo = _pai._rkFilhos[index]
                if antigo === newValue { return }
                _pai._rkRemoverFilho(antigo, preservar: false)
                _pai._rkInserirFilho(newValue, em: index, preservar: false)
            }
        }

        public func append(_ child: Entity, preservingWorldTransform: Bool = false) {
            _pai._rkInserirFilho(child, em: nil, preservar: preservingWorldTransform)
        }

        public func append(contentsOf array: [Entity], preservingWorldTransforms: Bool = false) {
            for e in array { _pai._rkInserirFilho(e, em: nil, preservar: preservingWorldTransforms) }
        }

        public func append<S>(contentsOf sequence: S, preservingWorldTransforms: Bool = false) where S: Sequence, S.Element: Entity {
            for e in sequence { _pai._rkInserirFilho(e, em: nil, preservar: preservingWorldTransforms) }
        }

        public func append(contentsOf children: Entity.ChildCollection, preservingWorldTransforms: Bool = false) {
            // os filhos mudam de pai durante o laço: percorre uma cópia
            let lista = children._pai._rkFilhos
            for e in lista { _pai._rkInserirFilho(e, em: nil, preservar: preservingWorldTransforms) }
        }

        public func remove(_ child: Entity, preservingWorldTransform: Bool = false) {
            _pai._rkRemoverFilho(child, preservar: preservingWorldTransform)
        }

        public func remove(at index: Int, preservingWorldTransform: Bool = false) {
            _pai._rkRemoverFilho(_pai._rkFilhos[index], preservar: preservingWorldTransform)
        }

        public func removeAll(keepCapacity: Bool = false, preservingWorldTransforms: Bool = false) {
            for e in _pai._rkFilhos { _pai._rkRemoverFilho(e, preservar: preservingWorldTransforms) }
            if !keepCapacity { _pai._rkFilhos = [] }
        }

        public func removeAll(preservingWorldTransforms: Bool = false) {
            for e in _pai._rkFilhos { _pai._rkRemoverFilho(e, preservar: preservingWorldTransforms) }
        }

        public func replaceAll(_ children: [Entity], preservingWorldTransforms: Bool = false) {
            _pai._rkSubstituirFilhos(children, preservar: preservingWorldTransforms)
        }

        public func replaceAll<S>(_ children: S, preservingWorldTransforms: Bool = false) where S: Sequence, S.Element: Entity {
            _pai._rkSubstituirFilhos(children.map { $0 as Entity }, preservar: preservingWorldTransforms)
        }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity.ChildCollection: CustomStringConvertible {
    public var description: String {
        "[" + _pai._rkFilhos.map { "\(type(of: $0))(\"\($0._rkNome)\")" }.joined(separator: ", ") + "]"
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity.ChildCollection {
    public struct IndexingIterator<Elements> where Elements: Collection {
        internal let _elements: Elements
        internal var _position: Elements.Index

        public init(_elements: Elements) {
            self._elements = _elements
            self._position = _elements.startIndex
        }

        public init(_elements: Elements, _position: Elements.Index) {
            self._elements = _elements
            self._position = _position
        }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Entity.ChildCollection.IndexingIterator: IteratorProtocol, Sequence {
    public typealias Element = Elements.Element
    public typealias Iterator = Entity.ChildCollection.IndexingIterator<Elements>

    public mutating func next() -> Elements.Element? {
        guard _position < _elements.endIndex else { return nil }
        let e = _elements[_position]
        _elements.formIndex(after: &_position)
        return e
    }
}

public protocol EntityCollection: Collection where Self.Element == Entity, Self.Index == Int {
    mutating func append(_ entity: Entity)
    mutating func append<S>(contentsOf sequence: S) where S: Sequence, S.Element: Entity
    mutating func insert(_ entity: Entity, beforeIndex index: Int)
    mutating func insert<S>(contentsOf sequence: S, beforeIndex index: Int) where S: Sequence, S.Element: Entity
    mutating func remove(_ entity: Entity)
    mutating func remove(at index: Int)
    mutating func removeAll()
    mutating func removeAll(where: (Entity) throws -> Bool) rethrows
    mutating func replaceAll<S>(_ entities: S) where S: Sequence, S.Element: Entity
}

extension EntityCollection {
    public mutating func append(_ entity: Entity) {
        insert(contentsOf: CollectionOfOne(entity), beforeIndex: endIndex)
    }

    public mutating func append<S>(contentsOf sequence: S) where S: Sequence, S.Element: Entity {
        insert(contentsOf: sequence, beforeIndex: endIndex)
    }

    public mutating func insert(_ entity: Entity, beforeIndex index: Int) {
        insert(contentsOf: CollectionOfOne(entity), beforeIndex: index)
    }

    public mutating func remove(_ entity: Entity) {
        if let i = firstIndex(where: { $0 === entity }) { remove(at: i) }
    }

    public mutating func removeAll() {
        while !isEmpty { remove(at: startIndex) }
    }

    public mutating func removeAll(where shouldBeRemoved: (Entity) throws -> Bool) rethrows {
        var i = startIndex
        while i < endIndex {
            if try shouldBeRemoved(self[i]) { remove(at: i) } else { i = index(after: i) }
        }
    }

    public mutating func replaceAll<S>(_ entities: S) where S: Sequence, S.Element: Entity {
        removeAll()
        append(contentsOf: entities)
    }
}

@available(macOS 10.15, *)
extension Entity.ChildCollection: EntityCollection {
    public func append<S>(contentsOf sequence: S) where S: Sequence, S.Element: Entity {
        for e in sequence { _pai._rkInserirFilho(e, em: nil, preservar: false) }
    }

    public func remove(_ child: Entity) { _pai._rkRemoverFilho(child, preservar: false) }

    public func insert<S>(contentsOf sequence: S, beforeIndex index: Int) where S: Sequence, S.Element: Entity {
        var i = index
        for e in sequence {
            _pai._rkInserirFilho(e, em: i, preservar: false)
            i += 1
        }
    }

    public func remove(at index: Int) { _pai._rkRemoverFilho(_pai._rkFilhos[index], preservar: false) }

    public func removeAll() {
        for e in _pai._rkFilhos { _pai._rkRemoverFilho(e, preservar: false) }
    }

    public func replaceAll<S>(_ children: S) where S: Sequence, S.Element: Entity {
        _pai._rkSubstituirFilhos(children.map { $0 as Entity }, preservar: false)
    }
}

// MARK: - HasHierarchy

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasHierarchy: Entity {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasHierarchy {
    public var parent: Entity? { _rkPai }

    public func setParent(_ parent: Entity?, preservingWorldTransform: Bool = false) {
        if let p = parent {
            p._rkInserirFilho(self, em: nil, preservar: preservingWorldTransform)
        } else if let p = _rkPai {
            p._rkRemoverFilho(self, preservar: preservingWorldTransform)
        }
    }

    public var children: Entity.ChildCollection {
        get { Entity.ChildCollection(_pai: self) }
        set {
            if newValue._pai !== self { _rkSubstituirFilhos(newValue._pai._rkFilhos, preservar: false) }
        }
        _modify {
            var c = Entity.ChildCollection(_pai: self)
            yield &c
            if c._pai !== self { _rkSubstituirFilhos(c._pai._rkFilhos, preservar: false) }
        }
    }

    public func addChild(_ entity: Entity, preservingWorldTransform: Bool = false) {
        _rkInserirFilho(entity, em: nil, preservar: preservingWorldTransform)
    }

    public func removeChild(_ entity: Entity, preservingWorldTransform: Bool = false) {
        _rkRemoverFilho(entity, preservar: preservingWorldTransform)
    }

    public func removeFromParent(preservingWorldTransform: Bool = false) {
        if let p = _rkPai {
            p._rkRemoverFilho(self, preservar: preservingWorldTransform)
        } else if let cena = _rkCena {
            cena._rkRemoverAncora(self)
        }
    }
}

// MARK: - HasTransform

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasTransform: Entity {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasTransform {
    public var transform: Transform {
        get { _rkTransformLocal }
        set { _rkTransformLocal = newValue }
    }

    public var scale: SIMD3<Float> {
        get { _rkTransformLocal.scale }
        set { _rkTransformLocal.scale = newValue }
        _modify {
            var t = _rkTransformLocal
            yield &t.scale
            _rkTransformLocal = t
        }
    }

    public func scale(relativeTo referenceEntity: Entity?) -> SIMD3<Float> { _rkMatriz(relativaA: referenceEntity).scale }

    public func setScale(_ scale: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        let d = _rkMatriz(relativaA: referenceEntity).decompose()
        _rkDefinirMatriz(REMatrix4x4F(translation: d.translation, rotation: d.rotation, scale: scale), relativaA: referenceEntity)
    }

    public var position: SIMD3<Float> {
        get { _rkTransformLocal.translation }
        set { _rkTransformLocal.translation = newValue }
        _modify {
            var t = _rkTransformLocal
            yield &t.translation
            _rkTransformLocal = t
        }
    }

    public func position(relativeTo referenceEntity: Entity?) -> SIMD3<Float> { _rkMatriz(relativaA: referenceEntity).translation }

    public func setPosition(_ position: SIMD3<Float>, relativeTo referenceEntity: Entity?) {
        var m = _rkMatriz(relativaA: referenceEntity)
        m.translation = position
        _rkDefinirMatriz(m, relativaA: referenceEntity)
    }

    public var orientation: simd_quatf {
        get { _rkTransformLocal.rotation }
        set { _rkTransformLocal.rotation = newValue }
        _modify {
            var t = _rkTransformLocal
            yield &t.rotation
            _rkTransformLocal = t
        }
    }

    public func orientation(relativeTo referenceEntity: Entity?) -> simd_quatf { _rkMatriz(relativaA: referenceEntity).rotation }

    public func setOrientation(_ orientation: simd_quatf, relativeTo referenceEntity: Entity?) {
        let d = _rkMatriz(relativaA: referenceEntity).decompose()
        _rkDefinirMatriz(REMatrix4x4F(translation: d.translation, rotation: orientation, scale: d.scale), relativaA: referenceEntity)
    }

    public func transformMatrix(relativeTo referenceEntity: Entity?) -> simd_float4x4 { _rkMatriz(relativaA: referenceEntity) }

    public func setTransformMatrix(_ transform: simd_float4x4, relativeTo referenceEntity: Entity?) {
        _rkDefinirMatriz(transform, relativaA: referenceEntity)
    }

    /// matriz que leva coordenadas do espaço de `ref` (nil = mundo) para o espaço desta entidade
    internal func _rkDoEspaco(_ ref: Entity?) -> simd_float4x4 {
        _rkMatrizMundo().inverse * (ref?._rkMatrizMundo() ?? _rkIdentidade4)
    }

    /// matriz que leva coordenadas desta entidade para o espaço de `ref` (nil = mundo)
    internal func _rkParaEspaco(_ ref: Entity?) -> simd_float4x4 {
        (ref?._rkMatrizMundo() ?? _rkIdentidade4).inverse * _rkMatrizMundo()
    }

    public func convert(position: SIMD3<Float>, from referenceEntity: Entity?) -> SIMD3<Float> {
        _rkAplicarPonto(_rkDoEspaco(referenceEntity), position)
    }

    public func convert(direction: SIMD3<Float>, from referenceEntity: Entity?) -> SIMD3<Float> {
        _rkDoEspaco(referenceEntity).rotation.act(direction)
    }

    public func convert(normal: SIMD3<Float>, from referenceEntity: Entity?) -> SIMD3<Float> {
        let m = simd_float3x3(_rkDoEspaco(referenceEntity)).inverse.transpose
        let n = m * normal
        let l = simd.length(n)
        return l > 0 ? n / l : n
    }

    public func convert(transform: Transform, from referenceEntity: Entity?) -> Transform {
        Transform(matrix: _rkDoEspaco(referenceEntity) * transform.matrix)
    }

    public func convert(position: SIMD3<Float>, to referenceEntity: Entity?) -> SIMD3<Float> {
        _rkAplicarPonto(_rkParaEspaco(referenceEntity), position)
    }

    public func convert(direction: SIMD3<Float>, to referenceEntity: Entity?) -> SIMD3<Float> {
        _rkParaEspaco(referenceEntity).rotation.act(direction)
    }

    public func convert(normal: SIMD3<Float>, to referenceEntity: Entity?) -> SIMD3<Float> {
        let m = simd_float3x3(_rkParaEspaco(referenceEntity)).inverse.transpose
        let n = m * normal
        let l = simd.length(n)
        return l > 0 ? n / l : n
    }

    public func convert(transform: Transform, to referenceEntity: Entity?) -> Transform {
        Transform(matrix: _rkParaEspaco(referenceEntity) * transform.matrix)
    }

    public func look(at target: SIMD3<Float>, from position: SIMD3<Float>, upVector: SIMD3<Float> = SIMD3<Float>(0, 1, 0), relativeTo referenceEntity: Entity?) {
        look(at: target, from: position, upVector: upVector, relativeTo: referenceEntity, forward: .negativeZ)
    }

    public func look(at target: SIMD3<Float>, from position: SIMD3<Float>, upVector: SIMD3<Float> = SIMD3<Float>(0, 1, 0), relativeTo referenceEntity: Entity?, forward: Entity.ForwardDirection = .negativeZ) {
        let direcao = target - position
        let comprimento = simd.length(direcao)
        var rotacao = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)
        if comprimento > 0 {
            let frente = direcao / comprimento
            // o eixo z local aponta para longe do alvo quando a frente é -Z (o padrão das câmeras)
            let z: SIMD3<Float> = forward == .negativeZ ? -frente : frente
            var x = simd.cross(upVector, z)
            if simd.length(x) < 1e-6 { x = simd.cross(SIMD3<Float>(1, 0, 0), z) }
            if simd.length(x) < 1e-6 { x = simd.cross(SIMD3<Float>(0, 0, 1), z) }
            x = simd.normalize(x)
            let y = simd.cross(z, x)
            rotacao = simd_quatf(simd_float3x3(columns: (x, y, z))).normalized
        }
        let escala = _rkMatriz(relativaA: referenceEntity).scale
        _rkDefinirMatriz(REMatrix4x4F(translation: position, rotation: rotacao, scale: escala), relativaA: referenceEntity)
    }

    public func move(to transform: Transform, relativeTo referenceEntity: Entity?) {
        _rkDefinirMatriz(transform.matrix, relativaA: referenceEntity)
    }

    public func move(to transform: simd_float4x4, relativeTo referenceEntity: Entity?) {
        _rkDefinirMatriz(transform, relativaA: referenceEntity)
    }

    public func visualBounds(recursive: Bool = true, relativeTo referenceEntity: Entity?, excludeInactive: Bool = false) -> BoundingBox {
        var caixa = BoundingBox()
        _rkAcumularLimites(recursivo: recursive, ref: referenceEntity, excluirInativos: excludeInactive, em: &caixa)
        return caixa
    }
}

// MARK: - Sincronização (local: sem SynchronizationService, cada entidade pertence a este processo)

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasSynchronization: Entity {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasSynchronization {
    public var synchronization: SynchronizationComponent? {
        get { _rkLer(SynchronizationComponent.self) }
        set { _rkGravar(SynchronizationComponent.self, newValue) }
    }

    public var isOwner: Bool { synchronization?.isOwner ?? true }

    public func requestOwnership(timeout: TimeInterval = 15, _ callback: @escaping (_ failure: SynchronizationComponent.OwnershipTransferCompletionResult) -> Void) {
        // sem serviço de sincronização na cena não há outro participante: a posse é concedida na hora
        var s = synchronization ?? SynchronizationComponent()
        s._rkDono = true
        synchronization = s
        callback(.granted)
    }

    public func withUnsynchronized(_ changes: () -> Void) {
        // nada é enviado pela rede neste módulo; as mudanças valem só localmente, como pede o método
        changes()
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct SynchronizationComponent: Component, Equatable {
    public enum OwnershipTransferMode {
        case autoAccept
        case manual
    }

    public enum OwnershipTransferCompletionResult {
        case granted
        case timedOut
    }

    internal var _rkIdentificador: UInt64
    internal var _rkDono: Bool = true

    public var identifier: UInt64 { _rkIdentificador }

    public var isOwner: Bool { _rkDono }

    public var ownershipTransferMode: SynchronizationComponent.OwnershipTransferMode = .autoAccept

    public init() { _rkIdentificador = _rkNovoID() }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> SynchronizationComponent { _rkLerComponente(coreComponent, SynchronizationComponent.self) }

    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: SynchronizationComponent.self) }

    public static func == (lhs: SynchronizationComponent, rhs: SynchronizationComponent) -> Bool {
        lhs._rkIdentificador == rhs._rkIdentificador && lhs._rkDono == rhs._rkDono && lhs.ownershipTransferMode == rhs.ownershipTransferMode
    }
}

// MARK: - Scene

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class Scene {
    nonisolated internal let _rkID: UInt64
    internal let _rkNome: String
    internal var _rkAncoras: [any HasAnchoring] = []
    internal weak var _rkOuvinte: Entity?

    internal init(_nome: String) {
        _rkID = _rkNovoID()
        _rkNome = _nome
    }

    public var __coreScene: __SceneRef { __SceneRef(_nucleo: self) }

    public var name: String { _rkNome }

    public var __audioListener: Entity? {
        get { _rkOuvinte }
        set { _rkOuvinte = newValue }
    }

    public var anchors: Scene.AnchorCollection {
        get { AnchorCollection(_cena: self) }
        set {
            if newValue._cena !== self { _rkSubstituirAncoras(newValue._cena._rkAncoras) }
        }
        _modify {
            var c = AnchorCollection(_cena: self)
            yield &c
            if c._cena !== self { _rkSubstituirAncoras(c._cena._rkAncoras) }
        }
    }

    public func addAnchor(_ anchor: any HasAnchoring) { _rkAdicionarAncora(anchor, em: nil) }

    public func removeAnchor(_ anchor: any HasAnchoring) { _rkRemoverAncora(anchor) }

    public static func __testInit(name: String) -> Scene { Scene(_nome: name) }

    public func findEntity(named name: String) -> Entity? {
        for a in _rkAncoras {
            if let e = a.findEntity(named: name) { return e }
        }
        return nil
    }

    public func findEntity(id: Entity.ID) -> Entity? {
        for a in _rkAncoras {
            if let e = a._rkProcurar(id: id) { return e }
        }
        return nil
    }

    internal func _rkAdicionarAncora(_ ancora: any HasAnchoring, em indice: Int?) {
        if let p = ancora._rkPai { p._rkRemoverFilho(ancora, preservar: true) }
        if let antiga = ancora._rkCena, antiga !== self { antiga._rkRemoverAncora(ancora) }
        if _rkAncoras.contains(where: { $0 === ancora }) { return }
        var i = indice ?? _rkAncoras.count
        if i > _rkAncoras.count { i = _rkAncoras.count }
        if i < 0 { i = 0 }
        _rkAncoras.insert(ancora, at: i)
        ancora._rkCena = self
    }

    internal func _rkRemoverAncora(_ ancora: Entity) {
        _rkAncoras.removeAll { $0 === ancora }
        if ancora._rkCena === self { ancora._rkCena = nil }
    }

    internal func _rkSubstituirAncoras(_ novas: [any HasAnchoring]) {
        for a in _rkAncoras { _rkRemoverAncora(a) }
        for a in novas { _rkAdicionarAncora(a, em: nil) }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene {
    public static func __fromCore(_ coreScene: __SceneRef) -> Scene { coreScene.__as(Scene.self) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene: Hashable {
    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }
    nonisolated public static func == (lhs: Scene, rhs: Scene) -> Bool { lhs === rhs }
    nonisolated public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene: Identifiable {
    nonisolated public var id: UInt64 { _rkID }
    public typealias ID = UInt64
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene: EventSource {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene {
    /// sem motor, o "ponteiro do núcleo" é o endereço do próprio objeto Scene
    public var __corePointer: OpaquePointer { OpaquePointer(Unmanaged.passUnretained(self).toOpaque()) }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene {
    @MainActor @preconcurrency public struct AnchorCollection: Collection {
        public typealias Element = any HasAnchoring
        public typealias Index = Int
        public typealias Indices = DefaultIndices<Scene.AnchorCollection>
        public typealias Iterator = Entity.ChildCollection.IndexingIterator<Scene.AnchorCollection>
        public typealias SubSequence = Slice<Scene.AnchorCollection>

        internal let _cena: Scene

        internal init(_cena: Scene) { self._cena = _cena }

        public __consuming func makeIterator() -> Scene.AnchorCollection.Iterator {
            Entity.ChildCollection.IndexingIterator(_elements: self)
        }

        public var startIndex: Int { 0 }

        public var endIndex: Int { _cena._rkAncoras.count }

        public func index(after i: Int) -> Int { i + 1 }

        public subscript(index: Int) -> any HasAnchoring {
            get { _cena._rkAncoras[index] }
            set {
                let antiga = _cena._rkAncoras[index]
                if antiga === newValue { return }
                _cena._rkRemoverAncora(antiga)
                _cena._rkAdicionarAncora(newValue, em: index)
            }
        }

        public func append(_ entity: any HasAnchoring) { _cena._rkAdicionarAncora(entity, em: nil) }

        public func append(contentsOf array: [any HasAnchoring]) {
            for a in array { _cena._rkAdicionarAncora(a, em: nil) }
        }

        public func append<S>(contentsOf sequence: S) where S: Sequence, S.Element: HasAnchoring {
            for a in sequence { _cena._rkAdicionarAncora(a, em: nil) }
        }

        public func remove(_ entity: any HasAnchoring) { _cena._rkRemoverAncora(entity) }

        public func remove(at index: Int) { _cena._rkRemoverAncora(_cena._rkAncoras[index]) }

        public func removeAll(keepCapacity: Bool = false) {
            for a in _cena._rkAncoras { _cena._rkRemoverAncora(a) }
            if !keepCapacity { _cena._rkAncoras = [] }
        }

        public func removeAll() {
            for a in _cena._rkAncoras { _cena._rkRemoverAncora(a) }
        }

        public func replaceAll(_ entities: [any HasAnchoring]) { _cena._rkSubstituirAncoras(entities) }

        public func replaceAll<S>(_ entities: S) where S: Sequence, S.Element: HasAnchoring {
            _cena._rkSubstituirAncoras(entities.map { $0 as any HasAnchoring })
        }
    }
}

// MARK: - Ancoragem

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public protocol HasAnchoring: Entity {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension HasAnchoring {
    public var anchoring: AnchoringComponent {
        get { _rkLer(AnchoringComponent.self) ?? AnchoringComponent(.world(transform: _rkIdentidade4)) }
        set { _rkGravarDinamico(newValue) }
    }

    public var anchorIdentifier: UUID? {
        if case .anchor(let identificador) = anchoring.target { return identificador }
        return nil
    }

    public func reanchor(_ target: AnchoringComponent.Target, preservingWorldTransform: Bool = true) {
        let mundo = _rkMatrizMundo()
        let atual = anchoring
        var novo = AnchoringComponent(target)
        novo._rkModo = atual._rkModo
        novo._rkSimulacao = atual._rkSimulacao
        anchoring = novo
        if preservingWorldTransform {
            _rkDefinirMatrizMundo(mundo)
        } else if case .world(let m) = target {
            _rkTransformLocal = Transform(matrix: m)
        }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public struct AnchoringComponent: Component, Equatable {
    public enum Target: Hashable {
        public struct Alignment: OptionSet {
            public static let horizontal: AnchoringComponent.Target.Alignment = Alignment(rawValue: 1 << 0)
            public static let vertical: AnchoringComponent.Target.Alignment = Alignment(rawValue: 1 << 1)
            public static let `any`: AnchoringComponent.Target.Alignment = Alignment(rawValue: (1 << 0) | (1 << 1))
            public let rawValue: UInt8
            public init(rawValue: UInt8) { self.rawValue = rawValue }
            public typealias ArrayLiteralElement = AnchoringComponent.Target.Alignment
            public typealias Element = AnchoringComponent.Target.Alignment
            public typealias RawValue = UInt8
        }

        public struct Classification: OptionSet {
            public static let wall: AnchoringComponent.Target.Classification = Classification(rawValue: 1 << 0)
            public static let floor: AnchoringComponent.Target.Classification = Classification(rawValue: 1 << 1)
            public static let ceiling: AnchoringComponent.Target.Classification = Classification(rawValue: 1 << 2)
            public static let table: AnchoringComponent.Target.Classification = Classification(rawValue: 1 << 3)
            public static let seat: AnchoringComponent.Target.Classification = Classification(rawValue: 1 << 4)
            public static let `any`: AnchoringComponent.Target.Classification = Classification(rawValue: UInt64.max)
            public let rawValue: UInt64
            public init(rawValue: UInt64) { self.rawValue = rawValue }
            public typealias ArrayLiteralElement = AnchoringComponent.Target.Classification
            public typealias Element = AnchoringComponent.Target.Classification
            public typealias RawValue = UInt64
        }

        case camera
        case world(transform: simd_float4x4)
        case anchor(identifier: UUID)
        case plane(_: AnchoringComponent.Target.Alignment, classification: AnchoringComponent.Target.Classification, minimumBounds: SIMD2<Float>)
        case image(group: String, name: String)
        case referenceImage(from: AnchoringComponent.ImageAnchoringSource)
        case object(group: String, name: String)
        case referenceObject(from: AnchoringComponent.ObjectAnchoringSource)
        case face
        case body

        public static func == (lhs: AnchoringComponent.Target, rhs: AnchoringComponent.Target) -> Bool {
            switch (lhs, rhs) {
            case (.camera, .camera), (.face, .face), (.body, .body):
                return true
            case let (.world(a), .world(b)):
                return _rkMatrizesIguais(a, b)
            case let (.anchor(a), .anchor(b)):
                return a == b
            case let (.plane(a1, c1, m1), .plane(a2, c2, m2)):
                return a1 == a2 && c1 == c2 && m1 == m2
            case let (.image(g1, n1), .image(g2, n2)):
                return g1 == g2 && n1 == n2
            case let (.object(g1, n1), .object(g2, n2)):
                return g1 == g2 && n1 == n2
            case let (.referenceImage(a), .referenceImage(b)):
                return a == b
            case let (.referenceObject(a), .referenceObject(b)):
                return a == b
            default:
                return false
            }
        }

        public func hash(into hasher: inout Hasher) {
            switch self {
            case .camera: hasher.combine(0)
            case .world(let m): hasher.combine(1); _rkHashMatriz(m, into: &hasher)
            case .anchor(let id): hasher.combine(2); hasher.combine(id)
            case .plane(let a, let c, let m): hasher.combine(3); hasher.combine(a.rawValue); hasher.combine(c.rawValue); hasher.combine(m)
            case .image(let g, let n): hasher.combine(4); hasher.combine(g); hasher.combine(n)
            case .referenceImage(let s): hasher.combine(5); hasher.combine(s)
            case .object(let g, let n): hasher.combine(6); hasher.combine(g); hasher.combine(n)
            case .referenceObject(let s): hasher.combine(7); hasher.combine(s)
            case .face: hasher.combine(8)
            case .body: hasher.combine(9)
            }
        }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }

    public let target: AnchoringComponent.Target
    internal var _rkModo: AnchoringComponent.TrackingMode = .continuous
    internal var _rkSimulacao: AnchoringComponent.PhysicsSimulation = .isolated

    public init(_ target: AnchoringComponent.Target) { self.target = target }

    public func __toCore(_ component: __ComponentRef) { _rkGravarComponente(self, component) }

    public static func __fromCore(_ coreComponent: __ComponentRef) -> AnchoringComponent { _rkLerComponente(coreComponent, AnchoringComponent.self) }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AnchoringComponent.self) }

    public static func == (a: AnchoringComponent, b: AnchoringComponent) -> Bool {
        a.target == b.target && a._rkModo == b._rkModo && a._rkSimulacao == b._rkSimulacao
    }
}

@available(macOS 10.15, *)
extension AnchoringComponent {
    public struct TrackingMode: Hashable {
        internal let _valor: UInt8
        internal init(_valor: UInt8) { self._valor = _valor }
        public static let once: AnchoringComponent.TrackingMode = TrackingMode(_valor: 0)
        public static let continuous: AnchoringComponent.TrackingMode = TrackingMode(_valor: 1)
        public static let predicted: AnchoringComponent.TrackingMode = TrackingMode(_valor: 2)
        public static func == (a: AnchoringComponent.TrackingMode, b: AnchoringComponent.TrackingMode) -> Bool { a._valor == b._valor }
        public func hash(into hasher: inout Hasher) { hasher.combine(_valor) }
    }

    public var trackingMode: AnchoringComponent.TrackingMode {
        get { _rkModo }
        set { _rkModo = newValue }
    }

    public init(_ target: AnchoringComponent.Target, trackingMode: AnchoringComponent.TrackingMode) {
        self.init(target)
        self._rkModo = trackingMode
    }
}

@available(macOS 10.15, *)
extension AnchoringComponent {
    public struct ObjectAnchoringSource: Equatable, Hashable {
        internal var _grupo: String?
        internal var _nome: String?
        internal var _dados: Data?

        public init(group: String, name: String) {
            _grupo = group
            _nome = name
            _dados = nil
        }

        public init(referenceObject data: Data) {
            _grupo = nil
            _nome = nil
            _dados = data
        }

        public static func == (a: AnchoringComponent.ObjectAnchoringSource, b: AnchoringComponent.ObjectAnchoringSource) -> Bool {
            a._grupo == b._grupo && a._nome == b._nome && a._dados == b._dados
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(_grupo); hasher.combine(_nome); hasher.combine(_dados)
        }
    }

    public struct ImageAnchoringSource: Equatable, Hashable {
        internal var _url: URL?
        internal var _tamanhoFisico: SIMD2<Float>?
        internal var _grupo: String?
        internal var _nome: String?

        public init(_ url: URL, physicalSize: SIMD2<Float>) {
            _url = url
            _tamanhoFisico = physicalSize
            _grupo = nil
            _nome = nil
        }

        public init(group: String, name: String) {
            _url = nil
            _tamanhoFisico = nil
            _grupo = group
            _nome = name
        }

        public static func == (a: AnchoringComponent.ImageAnchoringSource, b: AnchoringComponent.ImageAnchoringSource) -> Bool {
            a._url == b._url && a._tamanhoFisico == b._tamanhoFisico && a._grupo == b._grupo && a._nome == b._nome
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(_url); hasher.combine(_tamanhoFisico); hasher.combine(_grupo); hasher.combine(_nome)
        }
    }
}

@available(macOS 10.15, *)
extension AnchoringComponent {
    public enum PhysicsSimulation: Hashable {
        case none
        case isolated
    }

    public init(_ target: AnchoringComponent.Target, trackingMode: AnchoringComponent.TrackingMode, physicsSimulation: AnchoringComponent.PhysicsSimulation = .isolated) {
        self.init(target)
        self._rkModo = trackingMode
        self._rkSimulacao = physicsSimulation
    }

    public var physicsSimulation: AnchoringComponent.PhysicsSimulation {
        get { _rkSimulacao }
        set { _rkSimulacao = newValue }
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class AnchorEntity: Entity, HasAnchoring {
    public required init() {
        super.init()
        _rkGravarDinamico(AnchoringComponent(.world(transform: _rkIdentidade4)))
    }

    public init(_ target: AnchoringComponent.Target) {
        super.init()
        _rkGravarDinamico(AnchoringComponent(target))
        if case .world(let m) = target { _rkTransformLocal = Transform(matrix: m) }
    }

    public convenience init(world position: SIMD3<Float>) {
        self.init(.world(transform: REMatrix4x4F(translation: position)))
    }

    public convenience init(world transform: simd_float4x4) {
        self.init(.world(transform: transform))
    }

    public convenience init(plane alignment: AnchoringComponent.Target.Alignment, classification: AnchoringComponent.Target.Classification = .any, minimumBounds: SIMD2<Float> = [0, 0]) {
        self.init(.plane(alignment, classification: classification, minimumBounds: minimumBounds))
    }
}

@available(macOS 10.15, *)
extension AnchorEntity {
    public convenience init(_ target: AnchoringComponent.Target, trackingMode: AnchoringComponent.TrackingMode) {
        self.init(target)
        var a = anchoring
        a._rkModo = trackingMode
        anchoring = a
    }

    public convenience init(_ target: AnchoringComponent.Target, trackingMode: AnchoringComponent.TrackingMode, physicsSimulation: AnchoringComponent.PhysicsSimulation = .isolated) {
        self.init(target)
        var a = anchoring
        a._rkModo = trackingMode
        a._rkSimulacao = physicsSimulation
        anchoring = a
    }
}
