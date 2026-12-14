// mOS — RealityFoundation: recursos de malha e de forma. MeshResource guarda o conteúdo (modelos, partes, instâncias,
// esqueletos) em memória, e as primitivas (caixa com ou sem cantos arredondados, esfera, plano, cone, cilindro) saem com
// vértices, normais, coordenadas de textura e índices de triângulo calculados aqui. MeshBuffers / MeshBuffer /
// MeshDescriptor seguem o modelo do SDK, com a triangulação de polígonos e quads. ShapeResource descreve as formas de
// colisão (caixa, esfera, cápsula, casco convexo, malha estática) com limites e casco convexo calculados.
// Sem GPU: nada é enviado para o vídeo; o conteúdo fica pronto para quem quiser ler. Assinaturas do .swiftinterface.
import Foundation
import Darwin
import simd
import CoreGraphics

/// erro dos caminhos que o mOS não atende (formatos de arquivo sem leitor) ou de entrada inválida
internal struct _RKErro: LocalizedError {
    internal let mensagem: String
    internal init(_ mensagem: String) { self.mensagem = mensagem }
    internal var errorDescription: String? { mensagem }
}

// MARK: - Resource

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@preconcurrency public protocol Resource: Sendable {}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Resource {
    public static func __fromCore(_ coreAsset: __AssetRef) -> Self { coreAsset.__as(Self.self) }
}

// MARK: - MeshJointInfluence

@available(macOS 12.0, *)
public struct MeshJointInfluence {
    internal var _indice: Int
    internal var _peso: Float

    public init() {
        _indice = 0
        _peso = 0
    }

    public init(jointIndex: Int, weight: Float) {
        _indice = jointIndex
        _peso = weight
    }

    public var jointIndex: Int {
        get { _indice }
        set { _indice = newValue }
    }

    public var weight: Float {
        get { _peso }
        set { _peso = newValue }
    }
}

// MARK: - MeshBuffers

@available(macOS 12.0, *)
public enum MeshBuffers {
    public struct Identifier: Hashable, Equatable, CustomStringConvertible, Sendable {
        public let name: String
        public let isCustom: Bool
        public let isBlendShape: Bool

        internal init(_nome: String, _personalizado: Bool, _formaMista: Bool = false) {
            name = _nome
            isCustom = _personalizado
            isBlendShape = _formaMista
        }

        public static let positions: MeshBuffers.Identifier = Identifier(_nome: "positions", _personalizado: false)
        public static let normals: MeshBuffers.Identifier = Identifier(_nome: "normals", _personalizado: false)
        public static let tangents: MeshBuffers.Identifier = Identifier(_nome: "tangents", _personalizado: false)
        public static let bitangents: MeshBuffers.Identifier = Identifier(_nome: "bitangents", _personalizado: false)
        public static let textureCoordinates: MeshBuffers.Identifier = Identifier(_nome: "textureCoordinates", _personalizado: false)
        public static let triangleIndices: MeshBuffers.Identifier = Identifier(_nome: "triangleIndices", _personalizado: false)

        public var description: String { isCustom ? "custom(\(name))" : name }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(name)
            hasher.combine(isCustom)
            hasher.combine(isBlendShape)
        }

        public static func == (lhs: MeshBuffers.Identifier, rhs: MeshBuffers.Identifier) -> Bool {
            lhs.name == rhs.name && lhs.isCustom == rhs.isCustom && lhs.isBlendShape == rhs.isBlendShape
        }

        public var hashValue: Int {
            var h = Hasher()
            hash(into: &h)
            return h.finalize()
        }
    }

    public enum Rate {
        case vertex
        case face
        case faceVarying
    }

    public enum ElementType {
        case uInt8
        case uInt16
        case uInt32
        case int8
        case int16
        case int32
        case float
        case double
        case simd2Float
        case simd3Float
        case simd4Float
        case jointInfluence
    }
}

@available(macOS 12.0, *)
public protocol MeshBufferSemantic: Identifiable {
    associatedtype Element
    var id: MeshBuffers.Identifier { get }
}

@available(macOS 12.0, *)
extension MeshBuffers {
    public struct Semantic<Element>: MeshBufferSemantic {
        public let id: MeshBuffers.Identifier
        internal init(_id: MeshBuffers.Identifier) { id = _id }
        public typealias ID = MeshBuffers.Identifier
    }

    public static let positions: MeshBuffers.Semantic<SIMD3<Float>> = Semantic(_id: .positions)
    public static let normals: MeshBuffers.Semantic<SIMD3<Float>> = Semantic(_id: .normals)
    public static let tangents: MeshBuffers.Semantic<SIMD3<Float>> = Semantic(_id: .tangents)
    public static let bitangents: MeshBuffers.Semantic<SIMD3<Float>> = Semantic(_id: .bitangents)
    public static let textureCoordinates: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates)
    public static let triangleIndices: MeshBuffers.Semantic<UInt32> = Semantic(_id: .triangleIndices)

    public static func custom<Value>(_ name: String, type: Value.Type) -> MeshBuffers.Semantic<Value> {
        Semantic(_id: Identifier(_nome: name, _personalizado: true))
    }
}

@available(macOS 12.0, *)
extension MeshBuffers {
    public static let textureCoordinates1: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates1)
    public static let textureCoordinates2: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates2)
    public static let textureCoordinates3: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates3)
    public static let textureCoordinates4: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates4)
    public static let textureCoordinates5: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates5)
    public static let textureCoordinates6: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates6)
    public static let textureCoordinates7: MeshBuffers.Semantic<SIMD2<Float>> = Semantic(_id: .textureCoordinates7)
    public static let uv2: MeshBuffers.Semantic<SIMD4<Float>> = Semantic(_id: .uv2)
    public static let uv3: MeshBuffers.Semantic<SIMD4<Float>> = Semantic(_id: .uv3)
    public static let uv4: MeshBuffers.Semantic<SIMD4<Float>> = Semantic(_id: .uv4)
    public static let uv5: MeshBuffers.Semantic<SIMD4<Float>> = Semantic(_id: .uv5)
    public static let uv6: MeshBuffers.Semantic<SIMD4<Float>> = Semantic(_id: .uv6)
    public static let uv7: MeshBuffers.Semantic<SIMD4<Float>> = Semantic(_id: .uv7)

    /// índice 0 é o conjunto principal; 1 a 7 são os extras
    public static func textureCoordinates(_ index: Int) -> MeshBuffers.Semantic<SIMD2<Float>> {
        if index <= 0 { return Semantic(_id: .textureCoordinates) }
        return Semantic(_id: Identifier(_nome: "textureCoordinates\(index)", _personalizado: false))
    }
}

@available(macOS 12.0, *)
extension MeshBuffers.Identifier {
    public static let textureCoordinates1: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "textureCoordinates1", _personalizado: false)
    public static let textureCoordinates2: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "textureCoordinates2", _personalizado: false)
    public static let textureCoordinates3: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "textureCoordinates3", _personalizado: false)
    public static let textureCoordinates4: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "textureCoordinates4", _personalizado: false)
    public static let textureCoordinates5: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "textureCoordinates5", _personalizado: false)
    public static let textureCoordinates6: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "textureCoordinates6", _personalizado: false)
    public static let textureCoordinates7: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "textureCoordinates7", _personalizado: false)
    public static let uv2: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "uv2", _personalizado: false)
    public static let uv3: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "uv3", _personalizado: false)
    public static let uv4: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "uv4", _personalizado: false)
    public static let uv5: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "uv5", _personalizado: false)
    public static let uv6: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "uv6", _personalizado: false)
    public static let uv7: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "uv7", _personalizado: false)
}

@available(macOS 12.0, *)
extension MeshBuffers {
    public static let jointInfluences: MeshBuffers.Semantic<MeshJointInfluence> = Semantic(_id: .jointInfluences)
}

@available(macOS 12.0, *)
extension MeshBuffers.Identifier {
    public static let jointInfluences: MeshBuffers.Identifier = MeshBuffers.Identifier(_nome: "jointInfluences", _personalizado: false)
}

// MARK: - MeshBuffer

@available(macOS 12.0, *)
public struct MeshBuffer<Element>: Sequence {
    internal let _valores: [Element]
    internal let _indices: [UInt32]?

    internal init(_valores: [Element], _indices: [UInt32]?, _taxa: MeshBuffers.Rate = .vertex) {
        self._valores = _valores
        self._indices = _indices
        self.count = _indices?.count ?? _valores.count
        self.rate = _taxa
    }

    public struct Iterator: IteratorProtocol {
        internal let _buffer: MeshBuffer<Element>
        internal var _posicao: Int = 0

        internal init(_buffer: MeshBuffer<Element>) { self._buffer = _buffer }

        public mutating func next() -> Element? {
            guard _posicao < _buffer.count else { return nil }
            let v = _buffer._elemento(_posicao)
            _posicao += 1
            return v
        }
    }

    public __consuming func makeIterator() -> MeshBuffer<Element>.Iterator { Iterator(_buffer: self) }

    public let count: Int

    public var rate: MeshBuffers.Rate

    internal func _elemento(_ i: Int) -> Element {
        if let idx = _indices { return _valores[Int(idx[i])] }
        return _valores[i]
    }

    public var elements: [Element] {
        guard let idx = _indices else { return _valores }
        return idx.map { _valores[Int($0)] }
    }

    public func usingRate(_ rate: MeshBuffers.Rate) -> MeshBuffer<Element> {
        MeshBuffer(_valores: _valores, _indices: _indices, _taxa: rate)
    }

    /// percorre os elementos em grupos de dois (por exemplo, arestas)
    public func forEach(_ body: (Element, Element) throws -> Void) rethrows {
        var i = 0
        while i + 1 < count {
            try body(_elemento(i), _elemento(i + 1))
            i += 2
        }
    }

    /// percorre os elementos em grupos de três (por exemplo, triângulos)
    public func forEach(_ body: (Element, Element, Element) throws -> Void) rethrows {
        var i = 0
        while i + 2 < count {
            try body(_elemento(i), _elemento(i + 1), _elemento(i + 2))
            i += 3
        }
    }

    /// percorre os elementos em grupos de quatro (por exemplo, quads)
    public func forEach(_ body: (Element, Element, Element, Element) throws -> Void) rethrows {
        var i = 0
        while i + 3 < count {
            try body(_elemento(i), _elemento(i + 1), _elemento(i + 2), _elemento(i + 3))
            i += 4
        }
    }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == Int8 {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == Int8 { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == UInt8 {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == UInt8 { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == Int16 {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == Int16 { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == UInt16 {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == UInt16 { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == Int32 {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == Int32 { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == UInt32 {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == UInt32 { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == Float {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == Float { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == Double {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == Double { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == SIMD2<Float> {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == SIMD2<Float> { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == SIMD3<Float> {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == SIMD3<Float> { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == SIMD4<Float> {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == SIMD4<Float> { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffer where Element == MeshJointInfluence {
    public init(_ array: [Element]) { self.init(_valores: array, _indices: nil) }
    public init(elements: [Element], indices: [UInt32]) { self.init(_valores: elements, _indices: indices) }
    public init<S>(_ sequence: S) where S: Sequence, S.Element == MeshJointInfluence { self.init(_valores: Array(sequence), _indices: nil) }
}

@available(macOS 12.0, *)
extension MeshBuffers {
    public typealias Positions = MeshBuffer<SIMD3<Float>>
    public typealias Normals = MeshBuffer<SIMD3<Float>>
    public typealias Tangents = MeshBuffer<SIMD3<Float>>
    public typealias TextureCoordinates = MeshBuffer<SIMD2<Float>>
    public typealias TriangleIndices = MeshBuffer<UInt32>
}

@available(macOS 12.0, *)
extension MeshBuffers {
    public typealias UVs = MeshBuffer<SIMD4<Float>>
}

@available(macOS 15.0, *)
extension MeshBuffers {
    public static func blendShapeOffsets(named: String) -> MeshBuffers.Semantic<SIMD3<Float>> {
        Semantic(_id: Identifier(_nome: named, _personalizado: false, _formaMista: true))
    }

    public typealias BlendShapeOffsets = MeshBuffer<SIMD3<Float>>
}

@available(macOS 12.0, *)
extension MeshBuffers {
    public typealias JointInfluences = MeshBuffer<MeshJointInfluence>
}

// MARK: - AnyMeshBuffer

internal func _rkTipoElemento<T>(_ tipo: T.Type) -> MeshBuffers.ElementType {
    if T.self == UInt8.self { return .uInt8 }
    if T.self == UInt16.self { return .uInt16 }
    if T.self == UInt32.self { return .uInt32 }
    if T.self == Int8.self { return .int8 }
    if T.self == Int16.self { return .int16 }
    if T.self == Int32.self { return .int32 }
    if T.self == Float.self { return .float }
    if T.self == Double.self { return .double }
    if T.self == SIMD2<Float>.self { return .simd2Float }
    if T.self == SIMD3<Float>.self { return .simd3Float }
    if T.self == SIMD4<Float>.self { return .simd4Float }
    if T.self == MeshJointInfluence.self { return .jointInfluence }
    // o RealityKit aceita só os tipos de MeshBuffers.ElementType num buffer de malha
    preconditionFailure("MeshBuffer: tipo de elemento \(T.self) não é suportado por MeshBuffers.ElementType")
}

@available(macOS 12.0, *)
public struct AnyMeshBuffer {
    internal let _id: MeshBuffers.Identifier
    internal let _tipo: MeshBuffers.ElementType
    internal let _taxa: MeshBuffers.Rate
    internal let _contagem: Int
    internal let _caixa: Any
    /// reindexa os elementos (desfaz o compartilhamento de vértices) mantendo o tipo concreto
    internal let _reindexar: ([Int]) -> AnyMeshBuffer

    internal init<T>(_ id: MeshBuffers.Identifier, _ buffer: MeshBuffer<T>) {
        _id = id
        _tipo = _rkTipoElemento(T.self)
        _taxa = buffer.rate
        _contagem = buffer.count
        _caixa = buffer
        _reindexar = { mapa in
            let elementos = buffer.elements
            return AnyMeshBuffer(id, MeshBuffer<T>(_valores: mapa.map { elementos[$0] }, _indices: nil))
        }
    }

    public var id: MeshBuffers.Identifier { _id }

    public var count: Int { _contagem }

    public var rate: MeshBuffers.Rate { _taxa }

    public var elementType: MeshBuffers.ElementType { _tipo }

    public func get<Value>(_: Value.Type = Value.self) -> MeshBuffer<Value>? { _caixa as? MeshBuffer<Value> }
}

// MARK: - MeshBufferContainer

@available(macOS 12.0, *)
public protocol MeshBufferContainer {
    var buffers: [MeshBuffers.Identifier: AnyMeshBuffer] { get }
    subscript<S>(semantic: S) -> MeshBuffer<S.Element>? where S: MeshBufferSemantic { get set }
}

@available(macOS 12.0, *)
extension MeshBufferContainer {
    public var positions: MeshBuffers.Positions {
        get { self[semantic: MeshBuffers.positions] ?? MeshBuffer<SIMD3<Float>>([SIMD3<Float>]()) }
        set { self[semantic: MeshBuffers.positions] = newValue }
    }

    public var normals: MeshBuffers.Normals? {
        get { self[semantic: MeshBuffers.normals] }
        set { self[semantic: MeshBuffers.normals] = newValue }
    }

    public var tangents: MeshBuffers.Tangents? {
        get { self[semantic: MeshBuffers.tangents] }
        set { self[semantic: MeshBuffers.tangents] = newValue }
    }

    public var bitangents: MeshBuffers.Tangents? {
        get { self[semantic: MeshBuffers.bitangents] }
        set { self[semantic: MeshBuffers.bitangents] = newValue }
    }

    public var textureCoordinates: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates] }
        set { self[semantic: MeshBuffers.textureCoordinates] = newValue }
    }
}

@available(macOS 12.0, *)
extension MeshBufferContainer {
    public var textureCoordinates1: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates1] }
        set { self[semantic: MeshBuffers.textureCoordinates1] = newValue }
    }

    public var textureCoordinates2: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates2] }
        set { self[semantic: MeshBuffers.textureCoordinates2] = newValue }
    }

    public var textureCoordinates3: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates3] }
        set { self[semantic: MeshBuffers.textureCoordinates3] = newValue }
    }

    public var textureCoordinates4: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates4] }
        set { self[semantic: MeshBuffers.textureCoordinates4] = newValue }
    }

    public var textureCoordinates5: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates5] }
        set { self[semantic: MeshBuffers.textureCoordinates5] = newValue }
    }

    public var textureCoordinates6: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates6] }
        set { self[semantic: MeshBuffers.textureCoordinates6] = newValue }
    }

    public var textureCoordinates7: MeshBuffers.TextureCoordinates? {
        get { self[semantic: MeshBuffers.textureCoordinates7] }
        set { self[semantic: MeshBuffers.textureCoordinates7] = newValue }
    }

    public var uv2: MeshBuffers.UVs? {
        get { self[semantic: MeshBuffers.uv2] }
        set { self[semantic: MeshBuffers.uv2] = newValue }
    }

    public var uv3: MeshBuffers.UVs? {
        get { self[semantic: MeshBuffers.uv3] }
        set { self[semantic: MeshBuffers.uv3] = newValue }
    }

    public var uv4: MeshBuffers.UVs? {
        get { self[semantic: MeshBuffers.uv4] }
        set { self[semantic: MeshBuffers.uv4] = newValue }
    }

    public var uv5: MeshBuffers.UVs? {
        get { self[semantic: MeshBuffers.uv5] }
        set { self[semantic: MeshBuffers.uv5] = newValue }
    }

    public var uv6: MeshBuffers.UVs? {
        get { self[semantic: MeshBuffers.uv6] }
        set { self[semantic: MeshBuffers.uv6] = newValue }
    }

    public var uv7: MeshBuffers.UVs? {
        get { self[semantic: MeshBuffers.uv7] }
        set { self[semantic: MeshBuffers.uv7] = newValue }
    }
}

@available(macOS 15.0, *)
extension MeshBufferContainer {
    public func blendShapeOffsets(named: String) -> MeshBuffers.BlendShapeOffsets? {
        self[semantic: MeshBuffers.blendShapeOffsets(named: named)]
    }

    public mutating func setBlendShapeOffsets(named: String, buffer: MeshBuffers.BlendShapeOffsets?) {
        self[semantic: MeshBuffers.blendShapeOffsets(named: named)] = buffer
    }

    public var blendShapeNames: [String] {
        buffers.keys.filter { $0.isBlendShape }.map { $0.name }.sorted()
    }
}

/// leitura e gravação comuns dos contêineres: o dicionário guarda o buffer com o tipo apagado
internal func _rkLerBuffer<S: MeshBufferSemantic>(_ dic: [MeshBuffers.Identifier: AnyMeshBuffer], _ s: S) -> MeshBuffer<S.Element>? {
    dic[s.id]?.get(S.Element.self)
}

internal func _rkGravarBuffer<S: MeshBufferSemantic>(_ dic: inout [MeshBuffers.Identifier: AnyMeshBuffer], _ s: S, _ v: MeshBuffer<S.Element>?) {
    if let b = v { dic[s.id] = AnyMeshBuffer(s.id, b) } else { dic.removeValue(forKey: s.id) }
}

// MARK: - MeshDescriptor

@available(macOS 12.0, *)
public struct MeshDescriptor: MeshBufferContainer {
    public enum Materials {
        case allFaces(UInt32)
        case perFace([UInt32])
    }

    public enum Primitives {
        case triangles([UInt32])
        case polygons([UInt8], [UInt32])
        case trianglesAndQuads(triangles: [UInt32], quads: [UInt32])
    }

    internal var _buffers: [MeshBuffers.Identifier: AnyMeshBuffer] = [:]

    public init(name: String = "") {
        self.name = name
        self.materials = .allFaces(0)
        self.primitives = nil
    }

    public var name: String

    public var materials: MeshDescriptor.Materials

    public var primitives: MeshDescriptor.Primitives?

    public var buffers: [MeshBuffers.Identifier: AnyMeshBuffer] { _buffers }

    public subscript<S>(semantic: S) -> MeshBuffer<S.Element>? where S: MeshBufferSemantic {
        get { _rkLerBuffer(_buffers, semantic) }
        set { _rkGravarBuffer(&_buffers, semantic, newValue) }
    }
}

// MARK: - coleções de malha

@available(macOS 12.0, *)
public struct MeshModelCollection {
    internal var _itens: [MeshResource.Model] = []

    public var count: Int { _itens.count }
    public var isEmpty: Bool { _itens.isEmpty }

    public init() {}

    public init(_ models: [MeshResource.Model]) {
        for m in models { insert(m) }
    }

    public subscript(id: String) -> MeshResource.Model? { _itens.first { $0.id == id } }

    @discardableResult
    public mutating func insert(_ model: __owned MeshResource.Model) -> Bool {
        if _itens.contains(where: { $0.id == model.id }) { return false }
        _itens.append(model)
        return true
    }

    @discardableResult
    public mutating func update(_ model: __owned MeshResource.Model) -> MeshResource.Model? {
        if let i = _itens.firstIndex(where: { $0.id == model.id }) {
            let antigo = _itens[i]
            _itens[i] = model
            return antigo
        }
        _itens.append(model)
        return nil
    }

    @discardableResult
    public mutating func remove(id: String) -> MeshResource.Model? {
        guard let i = _itens.firstIndex(where: { $0.id == id }) else { return nil }
        return _itens.remove(at: i)
    }

    public mutating func removeAll() { _itens.removeAll() }
}

@available(macOS 12.0, *)
extension MeshModelCollection: Sequence {
    public struct Iterator: IteratorProtocol {
        internal var _base: IndexingIterator<[MeshResource.Model]>
        public mutating func next() -> MeshResource.Model? { _base.next() }
        public typealias Element = MeshResource.Model
    }

    public __consuming func makeIterator() -> MeshModelCollection.Iterator { Iterator(_base: _itens.makeIterator()) }

    public typealias Element = MeshResource.Model
}

@available(macOS 15.0, *)
extension MeshModelCollection: Collection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { _itens.count }
    public func index(after i: Int) -> Int { i + 1 }
    public func formIndex(after i: inout Int) { i += 1 }
    public subscript(position: Int) -> MeshResource.Model { _itens[position] }
    public typealias Index = Int
    public typealias Indices = DefaultIndices<MeshModelCollection>
    public typealias SubSequence = Slice<MeshModelCollection>
}

@available(macOS 12.0, *)
extension MeshModelCollection: ExpressibleByArrayLiteral {
    public init(arrayLiteral: MeshResource.Model...) { self.init(arrayLiteral) }
    public typealias ArrayLiteralElement = MeshResource.Model
}

@available(macOS 12.0, *)
public struct MeshPartCollection {
    internal var _itens: [MeshResource.Part] = []

    public var count: Int { _itens.count }
    public var isEmpty: Bool { _itens.isEmpty }

    public init() {}

    public init(_ parts: [MeshResource.Part]) {
        for p in parts { insert(p) }
    }

    public subscript(id: String) -> MeshResource.Part? { _itens.first { $0.id == id } }

    @discardableResult
    public mutating func insert(_ part: __owned MeshResource.Part) -> Bool {
        if _itens.contains(where: { $0.id == part.id }) { return false }
        _itens.append(part)
        return true
    }

    @discardableResult
    public mutating func update(_ part: __owned MeshResource.Part) -> MeshResource.Part? {
        if let i = _itens.firstIndex(where: { $0.id == part.id }) {
            let antigo = _itens[i]
            _itens[i] = part
            return antigo
        }
        _itens.append(part)
        return nil
    }

    @discardableResult
    public mutating func remove(id: String) -> MeshResource.Part? {
        guard let i = _itens.firstIndex(where: { $0.id == id }) else { return nil }
        return _itens.remove(at: i)
    }

    public mutating func removeAll() { _itens.removeAll() }
}

@available(macOS 12.0, *)
extension MeshPartCollection: Sequence {
    public struct Iterator: IteratorProtocol {
        internal var _base: IndexingIterator<[MeshResource.Part]>
        public mutating func next() -> MeshResource.Part? { _base.next() }
        public typealias Element = MeshResource.Part
    }

    public __consuming func makeIterator() -> MeshPartCollection.Iterator { Iterator(_base: _itens.makeIterator()) }

    public typealias Element = MeshResource.Part
}

@available(macOS 15.0, *)
extension MeshPartCollection: Collection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { _itens.count }
    public func index(after i: Int) -> Int { i + 1 }
    public func formIndex(after i: inout Int) { i += 1 }
    public subscript(position: Int) -> MeshResource.Part { _itens[position] }
    public typealias Index = Int
    public typealias Indices = DefaultIndices<MeshPartCollection>
    public typealias SubSequence = Slice<MeshPartCollection>
}

@available(macOS 12.0, *)
extension MeshPartCollection: ExpressibleByArrayLiteral {
    public init(arrayLiteral: MeshResource.Part...) { self.init(arrayLiteral) }
    public typealias ArrayLiteralElement = MeshResource.Part
}

@available(macOS 12.0, *)
public struct MeshInstanceCollection {
    internal var _itens: [MeshResource.Instance] = []

    public var count: Int { _itens.count }
    public var isEmpty: Bool { _itens.isEmpty }

    public init() {}

    public init(_ instances: [MeshResource.Instance]) {
        for i in instances { insert(i) }
    }

    public subscript(id: String) -> MeshResource.Instance? { _itens.first { $0.id == id } }

    @discardableResult
    public mutating func insert(_ instance: __owned MeshResource.Instance) -> Bool {
        if _itens.contains(where: { $0.id == instance.id }) { return false }
        _itens.append(instance)
        return true
    }

    @discardableResult
    public mutating func update(_ instance: __owned MeshResource.Instance) -> MeshResource.Instance? {
        if let i = _itens.firstIndex(where: { $0.id == instance.id }) {
            let antigo = _itens[i]
            _itens[i] = instance
            return antigo
        }
        _itens.append(instance)
        return nil
    }

    @discardableResult
    public mutating func remove(id: String) -> MeshResource.Instance? {
        guard let i = _itens.firstIndex(where: { $0.id == id }) else { return nil }
        return _itens.remove(at: i)
    }

    public mutating func removeAll() { _itens.removeAll() }
}

@available(macOS 12.0, *)
extension MeshInstanceCollection: Sequence {
    public struct Iterator: IteratorProtocol {
        internal var _base: IndexingIterator<[MeshResource.Instance]>
        public mutating func next() -> MeshResource.Instance? { _base.next() }
        public typealias Element = MeshResource.Instance
    }

    public __consuming func makeIterator() -> MeshInstanceCollection.Iterator { Iterator(_base: _itens.makeIterator()) }

    public typealias Element = MeshResource.Instance
}

@available(macOS 15.0, *)
extension MeshInstanceCollection: Collection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { _itens.count }
    public func index(after i: Int) -> Int { i + 1 }
    public func formIndex(after i: inout Int) { i += 1 }
    public subscript(position: Int) -> MeshResource.Instance { _itens[position] }
    public typealias Index = Int
    public typealias Indices = DefaultIndices<MeshInstanceCollection>
    public typealias SubSequence = Slice<MeshInstanceCollection>
}

@available(macOS 12.0, *)
extension MeshInstanceCollection: ExpressibleByArrayLiteral {
    public init(arrayLiteral: MeshResource.Instance...) { self.init(arrayLiteral) }
    public typealias ArrayLiteralElement = MeshResource.Instance
}

@available(macOS 15.0, *)
public struct MeshSkeletonCollection {
    internal var _itens: [MeshResource.Skeleton] = []

    public var count: Int { _itens.count }
    public var isEmpty: Bool { _itens.isEmpty }

    public init() {}

    public init(_ skeletons: [MeshResource.Skeleton]) {
        for s in skeletons { insert(s) }
    }

    public subscript(id: String) -> MeshResource.Skeleton? { _itens.first { $0.id == id } }

    @discardableResult
    public mutating func insert(_ skeleton: __owned MeshResource.Skeleton) -> Bool {
        if _itens.contains(where: { $0.id == skeleton.id }) { return false }
        _itens.append(skeleton)
        return true
    }

    @discardableResult
    public mutating func update(_ skeleton: __owned MeshResource.Skeleton) -> MeshResource.Skeleton? {
        if let i = _itens.firstIndex(where: { $0.id == skeleton.id }) {
            let antigo = _itens[i]
            _itens[i] = skeleton
            return antigo
        }
        _itens.append(skeleton)
        return nil
    }

    @discardableResult
    public mutating func remove(id: String) -> MeshResource.Skeleton? {
        guard let i = _itens.firstIndex(where: { $0.id == id }) else { return nil }
        return _itens.remove(at: i)
    }

    public mutating func removeAll() { _itens.removeAll() }
}

@available(macOS 15.0, *)
extension MeshSkeletonCollection: Sequence {
    public struct Iterator: IteratorProtocol {
        internal var _base: IndexingIterator<[MeshResource.Skeleton]>
        public mutating func next() -> MeshResource.Skeleton? { _base.next() }
        public typealias Element = MeshResource.Skeleton
    }

    public __consuming func makeIterator() -> MeshSkeletonCollection.Iterator { Iterator(_base: _itens.makeIterator()) }

    public typealias Element = MeshResource.Skeleton
}

@available(macOS 15.0, *)
extension MeshSkeletonCollection: Collection {
    public var startIndex: Int { 0 }
    public var endIndex: Int { _itens.count }
    public func index(after i: Int) -> Int { i + 1 }
    public func formIndex(after i: inout Int) { i += 1 }
    public subscript(position: Int) -> MeshResource.Skeleton { _itens[position] }
    public typealias Index = Int
    public typealias Indices = DefaultIndices<MeshSkeletonCollection>
    public typealias SubSequence = Slice<MeshSkeletonCollection>
}

@available(macOS 15.0, *)
extension MeshSkeletonCollection: ExpressibleByArrayLiteral {
    public init(arrayLiteral: MeshResource.Skeleton...) { self.init(arrayLiteral) }
    public typealias ArrayLiteralElement = MeshResource.Skeleton
}

// MARK: - MeshResource

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class MeshResource: Resource {
    internal var _rkConteudo: MeshResource.Contents

    nonisolated internal init(_conteudo: MeshResource.Contents) {
        _rkConteudo = _conteudo
    }

    /// maior índice de material usado pelas partes, mais um
    public var expectedMaterialCount: Int {
        var maior = -1
        for m in _rkConteudo.models {
            for p in m.parts { maior = Swift.max(maior, p.materialIndex) }
        }
        return maior + 1
    }

    public var bounds: BoundingBox { _rkLimitesConteudo(_rkConteudo) }

    @available(*, deprecated, message: "Use Entity.loadModel(named:in:) instead")
    public static func __load(named name: String, in bundle: Bundle? = nil) throws -> MeshResource {
        // o mOS não tem leitor de USD / .reality: o carregamento falha com erro, como no macOS diante de arquivo ilegível
        throw _RKErro("MeshResource: não foi possível carregar '\(name)': o formato USD/Reality não tem leitor neste sistema")
    }

    public static func generateBox(size: Float, cornerRadius: Float = 0) -> MeshResource {
        generateBox(width: size, height: size, depth: size, cornerRadius: cornerRadius, splitFaces: false)
    }

    public static func generateBox(size: SIMD3<Float>, cornerRadius: Float = 0) -> MeshResource {
        generateBox(width: size.x, height: size.y, depth: size.z, cornerRadius: cornerRadius, splitFaces: false)
    }

    public static func generateBox(width: Float, height: Float, depth: Float, cornerRadius: Float = 0, splitFaces: Bool = false) -> MeshResource {
        let meia = SIMD3<Float>(width, height, depth) * 0.5
        let r = Swift.max(0, cornerRadius)
        let partes = _rkPartesCaixa(meia: meia, raios: SIMD3<Float>(repeating: r), dividirFaces: splitFaces)
        return MeshResource(_conteudo: _rkConteudoDePartes(partes))
    }

    /// plano no XY, normal +Z
    public static func generatePlane(width: Float, height: Float, cornerRadius: Float = 0) -> MeshResource {
        let p = _rkParteGrade(largura: width, altura: height, segLargura: 1, segAltura: 1, raio: cornerRadius,
                              segCanto: cornerRadius > 0 ? 8 : 0, comUV: true, comNormais: true, noPlanoXZ: false)
        return MeshResource(_conteudo: _rkConteudoDePartes([p]))
    }

    /// plano no XZ, normal +Y
    public static func generatePlane(width: Float, depth: Float, cornerRadius: Float = 0) -> MeshResource {
        let p = _rkParteGrade(largura: width, altura: depth, segLargura: 1, segAltura: 1, raio: cornerRadius,
                              segCanto: cornerRadius > 0 ? 8 : 0, comUV: true, comNormais: true, noPlanoXZ: true)
        return MeshResource(_conteudo: _rkConteudoDePartes([p]))
    }

    public static func __generatePlane(width: Float = 1, widthSegmentCount: UInt = 1, depth: Float = 1, depthSegmentCount: UInt = 1, cornerRadius: Float = 0, cornerSegmentCount: UInt = 0, addUVs: Bool = true, addNormals: Bool = true) -> MeshResource {
        let p = _rkParteGrade(largura: width, altura: depth, segLargura: Swift.max(1, Int(widthSegmentCount)),
                              segAltura: Swift.max(1, Int(depthSegmentCount)), raio: cornerRadius,
                              segCanto: cornerRadius > 0 ? Swift.max(1, Int(cornerSegmentCount)) : 0,
                              comUV: addUVs, comNormais: addNormals, noPlanoXZ: true)
        return MeshResource(_conteudo: _rkConteudoDePartes([p]))
    }

    /// o plano oclusor só escreve profundidade: a geometria não leva UV nem normais
    public static func __generateOccluderPlane(width: Float, depth: Float, cornerRadius: Float = 0) -> MeshResource {
        let p = _rkParteGrade(largura: width, altura: depth, segLargura: 1, segAltura: 1, raio: cornerRadius,
                              segCanto: cornerRadius > 0 ? 8 : 0, comUV: false, comNormais: false, noPlanoXZ: true)
        return MeshResource(_conteudo: _rkConteudoDePartes([p]))
    }

    public static func generateSphere(radius: Float) -> MeshResource {
        MeshResource(_conteudo: _rkConteudoDePartes([_rkParteEsfera(raio: radius, fatias: 36, pilhas: 24)]))
    }
}

@available(macOS 10.15, *)
extension MeshResource {
    /// caixa com dois raios: o maior arredonda as arestas verticais (planta), o menor as horizontais;
    /// o canto vira um octante de elipsoide com esses semi-eixos
    public static func generateBox(size: SIMD3<Float>, majorCornerRadius: Float = 0.2, minorCornerRadius: Float = 0.05) -> MeshResource {
        let meia = size * 0.5
        let maior = Swift.max(0, majorCornerRadius)
        let menor = Swift.max(0, Swift.min(minorCornerRadius, maior))
        let partes = _rkPartesCaixa(meia: meia, raios: SIMD3<Float>(maior, menor, maior), dividirFaces: false)
        return MeshResource(_conteudo: _rkConteudoDePartes(partes))
    }

    public static func generateCone(height: Float, radius: Float) -> MeshResource {
        MeshResource(_conteudo: _rkConteudoDePartes([_rkParteCone(altura: height, raio: radius, fatias: 36)]))
    }

    public static func generateCylinder(height: Float, radius: Float) -> MeshResource {
        MeshResource(_conteudo: _rkConteudoDePartes([_rkParteCilindro(altura: height, raio: radius, fatias: 36)]))
    }
}

@available(macOS 10.15, *)
extension MeshResource {
    public convenience init(shape resource: ShapeResource) {
        self.init(_conteudo: _rkConteudoDePartes(resource._rkPartesMalha()))
    }

    public convenience init(shape resource: ShapeResource) async {
        self.init(_conteudo: _rkConteudoDePartes(resource._rkPartesMalha()))
    }
}

// MARK: Part / Model / Instance / Contents

@available(macOS 12.0, *)
extension MeshResource {
    public struct Part: MeshBufferContainer, Identifiable {
        public var id: String
        internal var _indiceMaterial: Int
        internal var _buffers: [MeshBuffers.Identifier: AnyMeshBuffer] = [:]
        internal var _esqueleto: String?
        internal var _influencias: MeshResource.JointInfluences?

        public var materialIndex: Int {
            get { _indiceMaterial }
            set { _indiceMaterial = newValue }
        }

        public init(id: String, materialIndex: Int) {
            self.id = id
            self._indiceMaterial = materialIndex
        }

        public var triangleIndices: MeshBuffers.TriangleIndices? {
            get { self[semantic: MeshBuffers.triangleIndices] }
            set { self[semantic: MeshBuffers.triangleIndices] = newValue }
        }

        public var buffers: [MeshBuffers.Identifier: AnyMeshBuffer] { _buffers }

        public subscript<S>(semantic: S) -> MeshBuffer<S.Element>? where S: MeshBufferSemantic {
            get { _rkLerBuffer(_buffers, semantic) }
            set { _rkGravarBuffer(&_buffers, semantic, newValue) }
        }

        public typealias ID = String
    }

    public struct Model: Identifiable {
        public var id: String
        public var parts: MeshPartCollection

        public init(id: String, parts: [MeshResource.Part]) {
            self.id = id
            self.parts = MeshPartCollection(parts)
        }

        @MainActor @preconcurrency public init(id modelID: String, descriptors: [MeshDescriptor]) throws {
            var partes: [MeshResource.Part] = []
            for (i, d) in descriptors.enumerated() {
                partes.append(contentsOf: try _rkPartesDeDescritor(d, indice: i))
            }
            self.id = modelID
            self.parts = MeshPartCollection(partes)
        }

        public typealias ID = String
    }

    public struct Instance: Identifiable {
        public var id: String
        public var model: String
        public var transform: simd_float4x4

        public init(id: String, model: String, at transform: simd_float4x4? = nil) {
            self.id = id
            self.model = model
            self.transform = transform ?? _rkIdentidade4
        }

        public typealias ID = String
    }

    public struct Contents {
        public var models: MeshModelCollection
        public var instances: MeshInstanceCollection
        internal var _esqueletos: MeshSkeletonCollection = MeshSkeletonCollection()

        public init() {
            models = MeshModelCollection()
            instances = MeshInstanceCollection()
        }
    }

    public var contents: MeshResource.Contents { _rkConteudo }

    public func replace(with content: MeshResource.Contents) throws {
        try _rkValidarConteudo(content)
        _rkConteudo = content
    }

    public static func generate(from content: MeshResource.Contents) throws -> MeshResource {
        try _rkValidarConteudo(content)
        return MeshResource(_conteudo: content)
    }

    public nonisolated convenience init(from content: MeshResource.Contents) async throws {
        try _rkValidarConteudo(content)
        self.init(_conteudo: content)
    }

    public static func generate(from descriptors: [MeshDescriptor]) throws -> MeshResource {
        var partes: [MeshResource.Part] = []
        for (i, d) in descriptors.enumerated() {
            partes.append(contentsOf: try _rkPartesDeDescritor(d, indice: i))
        }
        return MeshResource(_conteudo: _rkConteudoDePartes(partes))
    }
}

@available(macOS 15.0, *)
extension MeshResource {
    public struct Skeleton: Identifiable {
        public struct Joint: Equatable {
            public var name: String
            public var parentIndex: Int?
            public var inverseBindPoseMatrix: simd_float4x4
            public var restPoseTransform: Transform

            public init(name: String, parentIndex: Int?, inverseBindPoseMatrix: simd_float4x4, restPoseTransform: Transform) {
                self.name = name
                self.parentIndex = parentIndex
                self.inverseBindPoseMatrix = inverseBindPoseMatrix
                self.restPoseTransform = restPoseTransform
            }

            public static func == (a: MeshResource.Skeleton.Joint, b: MeshResource.Skeleton.Joint) -> Bool {
                a.name == b.name && a.parentIndex == b.parentIndex
                    && _rkMatrizesIguais(a.inverseBindPoseMatrix, b.inverseBindPoseMatrix) && a.restPoseTransform == b.restPoseTransform
            }
        }

        public var id: String
        public var joints: [MeshResource.Skeleton.Joint]

        public init(id: String, joints: [MeshResource.Skeleton.Joint]) {
            self.id = id
            self.joints = joints
        }

        /// falha quando as listas têm tamanhos diferentes ou um pai aponta para fora da lista / para um filho posterior
        public init?(id: String, jointNames: [String], inverseBindPoseMatrices: [simd_float4x4], restPoseTransforms: [Transform]? = nil, parentIndices: [Int?]? = nil) {
            let n = jointNames.count
            guard inverseBindPoseMatrices.count == n else { return nil }
            if let r = restPoseTransforms, r.count != n { return nil }
            if let p = parentIndices, p.count != n { return nil }
            var juntas: [MeshResource.Skeleton.Joint] = []
            for i in 0..<n {
                let pai: Int? = parentIndices?[i] ?? nil
                if let p = pai, p < 0 || p >= i { return nil }
                // sem pose de repouso explícita, a pose é a inversa da bind pose relativa ao pai
                let repouso: Transform
                if let r = restPoseTransforms {
                    repouso = r[i]
                } else {
                    let mundo = inverseBindPoseMatrices[i].inverse
                    if let p = pai {
                        repouso = Transform(matrix: inverseBindPoseMatrices[p] * mundo)
                    } else {
                        repouso = Transform(matrix: mundo)
                    }
                }
                juntas.append(Joint(name: jointNames[i], parentIndex: pai, inverseBindPoseMatrix: inverseBindPoseMatrices[i], restPoseTransform: repouso))
            }
            self.id = id
            self.joints = juntas
        }

        public typealias ID = String
    }
}

@available(macOS 15.0, *)
extension MeshResource.Part {
    public var skeletonID: String? {
        get { _esqueleto }
        set { _esqueleto = newValue }
    }

    public var jointInfluences: MeshResource.JointInfluences? {
        get { _influencias }
        set { _influencias = newValue }
    }
}

@available(macOS 15.0, *)
extension MeshResource {
    public struct JointInfluences {
        internal let _influencias: MeshBuffers.JointInfluences
        internal let _porVertice: Int

        public var influences: MeshBuffers.JointInfluences { _influencias }

        public init(influences: MeshBuffers.JointInfluences, influencesPerVertex: Int) {
            _influencias = influences
            _porVertice = influencesPerVertex
        }
    }
}

@available(macOS 15.0, *)
extension MeshResource.Contents {
    public var skeletons: MeshSkeletonCollection {
        get { _esqueletos }
        set { _esqueletos = newValue }
    }
}

@available(macOS 15.0, *)
extension MeshResource {
    public nonisolated convenience init(from descriptors: [MeshDescriptor]) async throws {
        var partes: [MeshResource.Part] = []
        for (i, d) in descriptors.enumerated() {
            partes.append(contentsOf: try _rkPartesDeDescritor(d, indice: i))
        }
        self.init(_conteudo: _rkConteudoDePartes(partes))
    }

    public nonisolated func replace(with content: MeshResource.Contents) async throws {
        try _rkValidarConteudo(content)
        await MainActor.run { self._rkConteudo = content }
    }
}

// MARK: - geração de geometria

internal func _rkConteudoDePartes(_ partes: [MeshResource.Part]) -> MeshResource.Contents {
    var c = MeshResource.Contents()
    c.models.insert(MeshResource.Model(id: "MeshModel", parts: partes))
    c.instances.insert(MeshResource.Instance(id: "MeshModel-0", model: "MeshModel"))
    return c
}

internal func _rkValidarConteudo(_ c: MeshResource.Contents) throws {
    for inst in c.instances {
        if c.models[inst.model] == nil {
            throw _RKErro("MeshResource.Contents: a instância '\(inst.id)' aponta para o modelo inexistente '\(inst.model)'")
        }
    }
    for m in c.models {
        for p in m.parts {
            let n = p.positions.count
            if let idx = p.triangleIndices {
                if idx.count % 3 != 0 {
                    throw _RKErro("MeshResource.Part '\(p.id)': triangleIndices precisa de múltiplo de 3 índices")
                }
                for i in idx where Int(i) >= n {
                    throw _RKErro("MeshResource.Part '\(p.id)': índice \(i) fora dos \(n) vértices")
                }
            }
        }
    }
}

internal func _rkLimitesConteudo(_ c: MeshResource.Contents) -> BoundingBox {
    var caixa = BoundingBox()
    if c.instances.isEmpty {
        for m in c.models {
            for p in m.parts {
                for v in p.positions { caixa.formUnion(v) }
            }
        }
        return caixa
    }
    for inst in c.instances {
        guard let m = c.models[inst.model] else { continue }
        for p in m.parts {
            for v in p.positions { caixa.formUnion(_rkAplicarPonto(inst.transform, v)) }
        }
    }
    return caixa
}

internal func _rkMontarParte(id: String, material: Int, posicoes: [SIMD3<Float>], normais: [SIMD3<Float>]?, uvs: [SIMD2<Float>]?, indices: [UInt32]) -> MeshResource.Part {
    var p = MeshResource.Part(id: id, materialIndex: material)
    p.positions = MeshBuffer<SIMD3<Float>>(posicoes)
    if let n = normais { p.normals = MeshBuffer<SIMD3<Float>>(n) }
    if let t = uvs { p.textureCoordinates = MeshBuffer<SIMD2<Float>>(t) }
    p.triangleIndices = MeshBuffer<UInt32>(indices)
    return p
}

/// coordenadas de um eixo da caixa: arco com espaçamento por tangente (as costuras entre faces casam a 45°)
internal func _rkCoordenadasEixo(meia h: Float, raio r: Float, segmentos cs: Int) -> [Float] {
    if cs == 0 || r <= 0 { return [-h, h] }
    let interno = h - r
    var lista: [Float] = []
    for k in 0...cs {
        let teta = Float.pi / 4 * (1 - Float(k) / Float(cs))
        lista.append(-interno - r * tanf(teta))
    }
    let inicio = interno <= 1e-7 ? 1 : 0
    for k in inicio...cs {
        let teta = Float.pi / 4 * (Float(k) / Float(cs))
        lista.append(interno + r * tanf(teta))
    }
    return lista
}

/// faces na ordem do RealityKit com splitFaces: frente (+Z), topo (+Y), trás (-Z), base (-Y), direita (+X), esquerda (-X).
/// cada face: eixo normal e sinal, eixos u e v com sinal (u × v = normal, triângulos anti-horários vistos de fora)
internal let _rkFacesCaixa: [(n: Int, sn: Float, u: Int, su: Float, v: Int, sv: Float)] = [
    (2, 1, 0, 1, 1, 1),
    (1, 1, 0, 1, 2, -1),
    (2, -1, 0, -1, 1, 1),
    (1, -1, 0, 1, 2, 1),
    (0, 1, 2, -1, 1, 1),
    (0, -1, 2, 1, 1, 1),
]

internal func _rkPartesCaixa(meia h0: SIMD3<Float>, raios r0: SIMD3<Float>, dividirFaces: Bool) -> [MeshResource.Part] {
    let h = SIMD3<Float>(Swift.max(h0.x, 0), Swift.max(h0.y, 0), Swift.max(h0.z, 0))
    var r = SIMD3<Float>(Swift.min(r0.x, h.x), Swift.min(r0.y, h.y), Swift.min(r0.z, h.z))
    r = SIMD3<Float>(Swift.max(r.x, 0), Swift.max(r.y, 0), Swift.max(r.z, 0))
    let arredondada = r.x > 0 || r.y > 0 || r.z > 0
    let cs = arredondada ? 8 : 0
    let interno = h - r
    var coords: [[Float]] = []
    for k in 0..<3 { coords.append(_rkCoordenadasEixo(meia: h[k], raio: r[k], segmentos: r[k] > 0 ? cs : 0)) }

    var partes: [MeshResource.Part] = []
    var pos: [SIMD3<Float>] = []
    var nor: [SIMD3<Float>] = []
    var uv: [SIMD2<Float>] = []
    var idx: [UInt32] = []

    for (f, face) in _rkFacesCaixa.enumerated() {
        if dividirFaces {
            pos = []; nor = []; uv = []; idx = []
        }
        var normalFace = SIMD3<Float>(repeating: 0)
        normalFace[face.n] = face.sn
        let ca = coords[face.u]
        let cb = coords[face.v]
        let base = UInt32(pos.count)
        for b in cb {
            for a in ca {
                var q = SIMD3<Float>(repeating: 0)
                q[face.n] = face.sn * h[face.n]
                q[face.u] = face.su * a
                q[face.v] = face.sv * b
                var p = q
                var n = normalFace
                if arredondada {
                    let dentro = q.clamped(lowerBound: -interno, upperBound: interno)
                    let d = q - dentro
                    var e = SIMD3<Float>(repeating: 0)
                    for k in 0..<3 { e[k] = r[k] > 0 ? d[k] / r[k] : 0 }
                    let le = simd.length(e)
                    if le > 1e-8 {
                        let pe = e / le
                        p = dentro + pe * r
                        var g = SIMD3<Float>(repeating: 0)
                        for k in 0..<3 { g[k] = r[k] > 0 ? pe[k] / r[k] : 0 }
                        if simd.length(g) > 1e-12 { n = simd.normalize(g) }
                    }
                }
                pos.append(p)
                nor.append(n)
                let hu = h[face.u] > 0 ? h[face.u] : 1
                let hv = h[face.v] > 0 ? h[face.v] : 1
                uv.append(SIMD2<Float>((a + hu) / (2 * hu), (b + hv) / (2 * hv)))
            }
        }
        let na = ca.count
        for j in 0..<(cb.count - 1) {
            for i in 0..<(na - 1) {
                let v00 = base + UInt32(j * na + i)
                let v10 = v00 + 1
                let v01 = v00 + UInt32(na)
                let v11 = v01 + 1
                idx.append(contentsOf: [v00, v10, v11, v00, v11, v01])
            }
        }
        if dividirFaces {
            partes.append(_rkMontarParte(id: "MeshPart\(f)", material: f, posicoes: pos, normais: nor, uvs: uv, indices: idx))
        }
    }
    if !dividirFaces {
        partes.append(_rkMontarParte(id: "MeshPart", material: 0, posicoes: pos, normais: nor, uvs: uv, indices: idx))
    }
    return partes
}

/// coordenadas de um eixo do plano: faixas dos cantos com segCanto segmentos e o miolo com segMiolo segmentos
internal func _rkCoordenadasPlano(meia h: Float, raio r: Float, segMiolo: Int, segCanto: Int) -> [Float] {
    let rr = Swift.max(0, Swift.min(r, h))
    var lista: [Float] = []
    let interno = h - rr
    if segCanto > 0 && rr > 0 {
        for k in 0..<segCanto { lista.append(-h + rr * Float(k) / Float(segCanto)) }
    }
    if interno > 1e-7 || rr <= 0 || segCanto == 0 {
        let a = (segCanto > 0 && rr > 0) ? -interno : -h
        let b = (segCanto > 0 && rr > 0) ? interno : h
        for k in 0...segMiolo { lista.append(a + (b - a) * Float(k) / Float(segMiolo)) }
    } else {
        lista.append(0)
    }
    if segCanto > 0 && rr > 0 {
        for k in 1...segCanto { lista.append(interno + rr * Float(k) / Float(segCanto)) }
    }
    return lista
}

/// grade retangular com cantos arredondados (mapeamento quadrado→quarto de disco nos cantos)
internal func _rkParteGrade(largura: Float, altura: Float, segLargura: Int, segAltura: Int, raio: Float, segCanto: Int,
                            comUV: Bool, comNormais: Bool, noPlanoXZ: Bool) -> MeshResource.Part {
    let hx = Swift.max(largura, 0) * 0.5
    let hy = Swift.max(altura, 0) * 0.5
    let r = Swift.max(0, Swift.min(raio, Swift.min(hx, hy)))
    let ca = _rkCoordenadasPlano(meia: hx, raio: r, segMiolo: segLargura, segCanto: segCanto)
    let cb = _rkCoordenadasPlano(meia: hy, raio: r, segMiolo: segAltura, segCanto: segCanto)
    let ix = hx - r
    let iy = hy - r
    var pos: [SIMD3<Float>] = []
    var uv: [SIMD2<Float>] = []
    for b in cb {
        for a in ca {
            var x = a
            var y = b
            if r > 0 {
                let cx = Swift.min(Swift.max(a, -ix), ix)
                let cy = Swift.min(Swift.max(b, -iy), iy)
                let dx = a - cx
                let dy = b - cy
                if dx != 0 && dy != 0 {
                    let l = (dx * dx + dy * dy).squareRoot()
                    let m = Swift.max(Swift.abs(dx), Swift.abs(dy))
                    x = cx + dx * m / l
                    y = cy + dy * m / l
                }
            }
            // XZ: u em +X, v em -Z (u × v = +Y); XY: u em +X, v em +Y (u × v = +Z)
            pos.append(noPlanoXZ ? SIMD3<Float>(x, 0, -y) : SIMD3<Float>(x, y, 0))
            let ux: Float = hx > 0 ? (x + hx) / (2 * hx) : 0.5
            let vy: Float = hy > 0 ? (y + hy) / (2 * hy) : 0.5
            uv.append(SIMD2<Float>(ux, vy))
        }
    }
    var idx: [UInt32] = []
    let na = ca.count
    for j in 0..<(cb.count - 1) {
        for i in 0..<(na - 1) {
            let v00 = UInt32(j * na + i)
            let v10 = v00 + 1
            let v01 = v00 + UInt32(na)
            let v11 = v01 + 1
            idx.append(contentsOf: [v00, v10, v11, v00, v11, v01])
        }
    }
    let normal: SIMD3<Float> = noPlanoXZ ? SIMD3<Float>(0, 1, 0) : SIMD3<Float>(0, 0, 1)
    return _rkMontarParte(id: "MeshPart", material: 0, posicoes: pos,
                          normais: comNormais ? [SIMD3<Float>](repeating: normal, count: pos.count) : nil,
                          uvs: comUV ? uv : nil, indices: idx)
}

/// esfera UV com Y para cima; θ = 0 em +Z, crescendo para +X
internal func _rkParteEsfera(raio: Float, fatias: Int, pilhas: Int, deslocTopo: Float = 0, deslocBase: Float = 0) -> MeshResource.Part {
    var pos: [SIMD3<Float>] = []
    var nor: [SIMD3<Float>] = []
    var uv: [SIMD2<Float>] = []
    // linhas de latitude; numa cápsula (deslocamentos ≠ 0) o equador é duplicado para formar a faixa do cilindro
    var linhas: [(phi: Float, dy: Float)] = []
    let capsula = deslocTopo != 0 || deslocBase != 0
    for i in 0...pilhas {
        let phi = Float.pi * Float(i) / Float(pilhas)
        if capsula && i * 2 == pilhas {
            linhas.append((phi, deslocTopo))
            linhas.append((phi, deslocBase))
        } else {
            linhas.append((phi, i * 2 < pilhas ? deslocTopo : deslocBase))
        }
    }
    let alturaTotal = 2 * raio + (deslocTopo - deslocBase)
    for (phi, dy) in linhas {
        let s = sinf(phi)
        let c = cosf(phi)
        for j in 0...fatias {
            let teta = 2 * Float.pi * Float(j) / Float(fatias)
            let n = SIMD3<Float>(s * sinf(teta), c, s * cosf(teta))
            let p = n * raio + SIMD3<Float>(0, dy, 0)
            pos.append(p)
            nor.append(n)
            let v: Float = alturaTotal > 0 ? (p.y + alturaTotal * 0.5) / alturaTotal : 0.5
            uv.append(SIMD2<Float>(Float(j) / Float(fatias), v))
        }
    }
    var idx: [UInt32] = []
    let nl = linhas.count
    let w = fatias + 1
    for i in 0..<(nl - 1) {
        for j in 0..<fatias {
            let a = UInt32(i * w + j)
            let b = UInt32((i + 1) * w + j)
            let b1 = b + 1
            let a1 = a + 1
            if i != nl - 2 { idx.append(contentsOf: [a, b, b1]) }
            if i != 0 { idx.append(contentsOf: [a, b1, a1]) }
        }
    }
    return _rkMontarParte(id: "MeshPart", material: 0, posicoes: pos, normais: nor, uvs: uv, indices: idx)
}

internal func _rkParteCilindro(altura: Float, raio: Float, fatias: Int) -> MeshResource.Part {
    var pos: [SIMD3<Float>] = []
    var nor: [SIMD3<Float>] = []
    var uv: [SIMD2<Float>] = []
    var idx: [UInt32] = []
    let hy = altura * 0.5
    // lateral: anel de cima (linha 0) e de baixo (linha 1)
    for (linha, y) in [hy, -hy].enumerated() {
        for j in 0...fatias {
            let teta = 2 * Float.pi * Float(j) / Float(fatias)
            let n = SIMD3<Float>(sinf(teta), 0, cosf(teta))
            pos.append(SIMD3<Float>(n.x * raio, y, n.z * raio))
            nor.append(n)
            uv.append(SIMD2<Float>(Float(j) / Float(fatias), linha == 0 ? 1 : 0))
        }
    }
    let w = UInt32(fatias + 1)
    for j in 0..<UInt32(fatias) {
        let a = j
        let b = w + j
        idx.append(contentsOf: [a, b, b + 1, a, b + 1, a + 1])
    }
    // tampas
    for (y, normalY) in [(hy, Float(1)), (-hy, Float(-1))] {
        let centro = UInt32(pos.count)
        pos.append(SIMD3<Float>(0, y, 0))
        nor.append(SIMD3<Float>(0, normalY, 0))
        uv.append(SIMD2<Float>(0.5, 0.5))
        for j in 0...fatias {
            let teta = 2 * Float.pi * Float(j) / Float(fatias)
            let s = sinf(teta)
            let c = cosf(teta)
            pos.append(SIMD3<Float>(s * raio, y, c * raio))
            nor.append(SIMD3<Float>(0, normalY, 0))
            uv.append(SIMD2<Float>(0.5 + 0.5 * s, 0.5 - 0.5 * c * normalY))
        }
        for j in 0..<UInt32(fatias) {
            let p0 = centro + 1 + j
            if normalY > 0 { idx.append(contentsOf: [centro, p0, p0 + 1]) } else { idx.append(contentsOf: [centro, p0 + 1, p0]) }
        }
    }
    return _rkMontarParte(id: "MeshPart", material: 0, posicoes: pos, normais: nor, uvs: uv, indices: idx)
}

internal func _rkParteCone(altura: Float, raio: Float, fatias: Int) -> MeshResource.Part {
    var pos: [SIMD3<Float>] = []
    var nor: [SIMD3<Float>] = []
    var uv: [SIMD2<Float>] = []
    var idx: [UInt32] = []
    let hy = altura * 0.5
    // normal da lateral: componente radial ∝ altura, vertical ∝ raio
    func normalLateral(_ teta: Float) -> SIMD3<Float> {
        let v = SIMD3<Float>(sinf(teta) * altura, raio, cosf(teta) * altura)
        let l = simd.length(v)
        return l > 0 ? v / l : SIMD3<Float>(0, 1, 0)
    }
    // ápice repetido por fatia (normal no meio da fatia) e anel da base
    for j in 0..<fatias {
        let tetaMeio = 2 * Float.pi * (Float(j) + 0.5) / Float(fatias)
        pos.append(SIMD3<Float>(0, hy, 0))
        nor.append(normalLateral(tetaMeio))
        uv.append(SIMD2<Float>((Float(j) + 0.5) / Float(fatias), 1))
    }
    let baseAnel = UInt32(pos.count)
    for j in 0...fatias {
        let teta = 2 * Float.pi * Float(j) / Float(fatias)
        pos.append(SIMD3<Float>(sinf(teta) * raio, -hy, cosf(teta) * raio))
        nor.append(normalLateral(teta))
        uv.append(SIMD2<Float>(Float(j) / Float(fatias), 0))
    }
    for j in 0..<UInt32(fatias) {
        idx.append(contentsOf: [j, baseAnel + j, baseAnel + j + 1])
    }
    // base
    let centro = UInt32(pos.count)
    pos.append(SIMD3<Float>(0, -hy, 0))
    nor.append(SIMD3<Float>(0, -1, 0))
    uv.append(SIMD2<Float>(0.5, 0.5))
    for j in 0...fatias {
        let teta = 2 * Float.pi * Float(j) / Float(fatias)
        let s = sinf(teta)
        let c = cosf(teta)
        pos.append(SIMD3<Float>(s * raio, -hy, c * raio))
        nor.append(SIMD3<Float>(0, -1, 0))
        uv.append(SIMD2<Float>(0.5 + 0.5 * s, 0.5 + 0.5 * c))
    }
    for j in 0..<UInt32(fatias) {
        let p0 = centro + 1 + j
        idx.append(contentsOf: [centro, p0 + 1, p0])
    }
    return _rkMontarParte(id: "MeshPart", material: 0, posicoes: pos, normais: nor, uvs: uv, indices: idx)
}

/// triângulos soltos (um vértice por canto) com normal plana por face
internal func _rkParteTriangulos(_ pontos: [SIMD3<Float>], _ tris: [UInt32], id: String) -> MeshResource.Part {
    var pos: [SIMD3<Float>] = []
    var nor: [SIMD3<Float>] = []
    var idx: [UInt32] = []
    var t = 0
    while t + 2 < tris.count {
        let a = pontos[Int(tris[t])]
        let b = pontos[Int(tris[t + 1])]
        let c = pontos[Int(tris[t + 2])]
        var n = simd.cross(b - a, c - a)
        let l = simd.length(n)
        n = l > 0 ? n / l : SIMD3<Float>(0, 1, 0)
        let base = UInt32(pos.count)
        pos.append(contentsOf: [a, b, c])
        nor.append(contentsOf: [n, n, n])
        idx.append(contentsOf: [base, base + 1, base + 2])
        t += 3
    }
    return _rkMontarParte(id: id, material: 0, posicoes: pos, normais: nor, uvs: nil, indices: idx)
}

// MARK: - descritor → partes

internal func _rkPartesDeDescritor(_ d: MeshDescriptor, indice: Int) throws -> [MeshResource.Part] {
    guard let prim = d.primitives else {
        throw _RKErro("MeshDescriptor '\(d.name)': primitives não foi definido")
    }
    guard let posicoes = d.buffers[.positions] else {
        throw _RKErro("MeshDescriptor '\(d.name)': falta o buffer de posições")
    }
    let nVertices = posicoes.count
    // cantos de cada triângulo: (vértice, face, canto na ordem do descritor)
    var cantos: [(v: Int, f: Int, k: Int)] = []
    var nFaces = 0
    switch prim {
    case .triangles(let idx):
        guard idx.count % 3 == 0 else { throw _RKErro("MeshDescriptor '\(d.name)': triangles precisa de múltiplo de 3 índices") }
        for k in 0..<idx.count { cantos.append((Int(idx[k]), k / 3, k)) }
        nFaces = idx.count / 3
    case .polygons(let contagens, let idx):
        var o = 0
        for (f, c) in contagens.enumerated() {
            let n = Int(c)
            guard n >= 3, o + n <= idx.count else { throw _RKErro("MeshDescriptor '\(d.name)': polígono \(f) inválido") }
            for i in 1..<(n - 1) {
                for k in [o, o + i, o + i + 1] { cantos.append((Int(idx[k]), f, k)) }
            }
            o += n
        }
        nFaces = contagens.count
    case .trianglesAndQuads(let tris, let quads):
        guard tris.count % 3 == 0, quads.count % 4 == 0 else {
            throw _RKErro("MeshDescriptor '\(d.name)': trianglesAndQuads com contagem de índices inválida")
        }
        for k in 0..<tris.count { cantos.append((Int(tris[k]), k / 3, k)) }
        let nt = tris.count / 3
        var q = 0
        while q + 3 < quads.count {
            let f = nt + q / 4
            let base = tris.count + q
            for k in [0, 1, 2, 0, 2, 3] {
                cantos.append((Int(quads[q + k]), f, base + k))
            }
            q += 4
        }
        nFaces = nt + quads.count / 4
    }
    for c in cantos where c.v < 0 || c.v >= nVertices {
        throw _RKErro("MeshDescriptor '\(d.name)': índice de vértice \(c.v) fora dos \(nVertices) vértices")
    }
    // agrupa as faces por material
    var grupos: [(material: Int, triangulos: [Int])] = []
    let nTri = cantos.count / 3
    switch d.materials {
    case .allFaces(let m):
        grupos = [(Int(m), Array(0..<nTri))]
    case .perFace(let lista):
        guard lista.count == nFaces else {
            throw _RKErro("MeshDescriptor '\(d.name)': perFace tem \(lista.count) materiais para \(nFaces) faces")
        }
        var porMaterial: [Int: [Int]] = [:]
        var ordem: [Int] = []
        for t in 0..<nTri {
            let m = Int(lista[cantos[t * 3].f])
            if porMaterial[m] == nil { ordem.append(m) }
            porMaterial[m, default: []].append(t)
        }
        grupos = ordem.map { ($0, porMaterial[$0] ?? []) }
    }
    let soVertice = d.buffers.values.allSatisfy { $0.rate == .vertex }
    let nomeBase = d.name.isEmpty ? "MeshPart\(indice)" : d.name
    var partes: [MeshResource.Part] = []
    for (g, grupo) in grupos.enumerated() {
        var parte = MeshResource.Part(id: grupos.count > 1 ? "\(nomeBase)-\(g)" : nomeBase, materialIndex: grupo.material)
        var indices: [UInt32] = []
        if soVertice {
            for (id, b) in d.buffers where id != .triangleIndices { parte._buffers[id] = b }
            for t in grupo.triangulos {
                for c in 0..<3 { indices.append(UInt32(cantos[t * 3 + c].v)) }
            }
        } else {
            // há buffers por face ou por canto: um vértice novo por canto
            var mapaV: [Int] = []
            var mapaF: [Int] = []
            var mapaK: [Int] = []
            for t in grupo.triangulos {
                for c in 0..<3 {
                    let x = cantos[t * 3 + c]
                    mapaV.append(x.v)
                    mapaF.append(x.f)
                    mapaK.append(x.k)
                }
            }
            for (id, b) in d.buffers where id != .triangleIndices {
                let mapa: [Int]
                switch b.rate {
                case .vertex: mapa = mapaV
                case .face: mapa = mapaF
                case .faceVarying: mapa = mapaK
                }
                guard (mapa.max() ?? -1) < b.count else {
                    throw _RKErro("MeshDescriptor '\(d.name)': o buffer \(id) tem \(b.count) elementos, poucos para a taxa \(b.rate)")
                }
                parte._buffers[id] = b._reindexar(mapa)
            }
            indices = (0..<UInt32(mapaV.count)).map { $0 }
        }
        parte.triangleIndices = MeshBuffer<UInt32>(indices)
        partes.append(parte)
    }
    return partes
}

// MARK: - ShapeResource

internal enum _RKForma: @unchecked Sendable {
    case caixa(meia: SIMD3<Float>)
    case esfera(raio: Float)
    case capsula(altura: Float, raio: Float)
    case convexo(pontos: [SIMD3<Float>], triangulos: [UInt32])
    case malhaEstatica(pontos: [SIMD3<Float>], triangulos: [UInt32])
}

internal struct _RKFormaPosta: @unchecked Sendable {
    internal var forma: _RKForma
    internal var rotacao: simd_quatf
    internal var translacao: SIMD3<Float>

    internal func ponto(_ p: SIMD3<Float>) -> SIMD3<Float> { rotacao.act(p) + translacao }

    internal var limites: BoundingBox {
        var caixa = BoundingBox()
        switch forma {
        case .caixa(let h):
            for sx in [Float(-1), 1] {
                for sy in [Float(-1), 1] {
                    for sz in [Float(-1), 1] { caixa.formUnion(ponto(h * SIMD3<Float>(sx, sy, sz))) }
                }
            }
        case .esfera(let r):
            caixa.formUnion(BoundingBox(min: translacao - SIMD3<Float>(repeating: r), max: translacao + SIMD3<Float>(repeating: r)))
        case .capsula(let a, let r):
            let meioSeg = Swift.max(0, a * 0.5 - r)
            for y in [meioSeg, -meioSeg] {
                let c = ponto(SIMD3<Float>(0, y, 0))
                caixa.formUnion(BoundingBox(min: c - SIMD3<Float>(repeating: r), max: c + SIMD3<Float>(repeating: r)))
            }
        case .convexo(let pts, _), .malhaEstatica(let pts, _):
            for p in pts { caixa.formUnion(ponto(p)) }
        }
        return caixa
    }
}

/// casco convexo incremental: devolve os triângulos (índices em `pontos`) com a normal para fora; vazio se os pontos forem coplanares
internal func _rkCascoConvexo(_ pontos: [SIMD3<Float>]) -> [UInt32] {
    let n = pontos.count
    guard n >= 4 else { return [] }
    var minB = pontos[0]
    var maxB = pontos[0]
    for p in pontos {
        minB = pointwiseMin(minB, p)
        maxB = pointwiseMax(maxB, p)
    }
    let eps: Float = Swift.max(1e-6, simd.length(maxB - minB) * 1e-6)
    // tetraedro inicial: dois pontos distantes, o mais longe da reta e o mais longe do plano
    var i0 = 0
    var i1 = 0
    for i in 0..<n {
        if pontos[i].x < pontos[i0].x { i0 = i }
        if pontos[i].x > pontos[i1].x { i1 = i }
    }
    if i0 == i1 {
        var melhor: Float = -1
        for i in 0..<n where simd.distance(pontos[i], pontos[i0]) > melhor {
            melhor = simd.distance(pontos[i], pontos[i0])
            i1 = i
        }
    }
    if simd.distance(pontos[i0], pontos[i1]) <= eps { return [] }
    var i2 = -1
    var melhorD: Float = eps
    let eixo = simd.normalize(pontos[i1] - pontos[i0])
    for i in 0..<n {
        let v = pontos[i] - pontos[i0]
        let d = simd.length(v - eixo * simd.dot(v, eixo))
        if d > melhorD {
            melhorD = d
            i2 = i
        }
    }
    if i2 < 0 { return [] }
    let normalBase = simd.normalize(simd.cross(pontos[i1] - pontos[i0], pontos[i2] - pontos[i0]))
    var i3 = -1
    melhorD = eps
    for i in 0..<n {
        let d = Swift.abs(simd.dot(pontos[i] - pontos[i0], normalBase))
        if d > melhorD {
            melhorD = d
            i3 = i
        }
    }
    if i3 < 0 { return [] }

    var faces: [(Int, Int, Int)] = []
    let centro = (pontos[i0] + pontos[i1] + pontos[i2] + pontos[i3]) * 0.25
    func orientada(_ a: Int, _ b: Int, _ c: Int) -> (Int, Int, Int) {
        let nrm = simd.cross(pontos[b] - pontos[a], pontos[c] - pontos[a])
        return simd.dot(nrm, pontos[a] - centro) >= 0 ? (a, b, c) : (a, c, b)
    }
    faces = [orientada(i0, i1, i2), orientada(i0, i1, i3), orientada(i0, i2, i3), orientada(i1, i2, i3)]
    let usados: Set<Int> = [i0, i1, i2, i3]
    for p in 0..<n where !usados.contains(p) {
        var visiveis: [Int] = []
        for (fi, f) in faces.enumerated() {
            let nrm = simd.cross(pontos[f.1] - pontos[f.0], pontos[f.2] - pontos[f.0])
            let l = simd.length(nrm)
            if l <= 0 { continue }
            if simd.dot(nrm / l, pontos[p] - pontos[f.0]) > eps { visiveis.append(fi) }
        }
        if visiveis.isEmpty { continue }
        // arestas do horizonte: as das faces visíveis cuja oposta não é de face visível
        var arestas: Set<Int64> = []
        func chave(_ a: Int, _ b: Int) -> Int64 { Int64(a) << 32 | Int64(b) }
        for fi in visiveis {
            let f = faces[fi]
            arestas.insert(chave(f.0, f.1))
            arestas.insert(chave(f.1, f.2))
            arestas.insert(chave(f.2, f.0))
        }
        var novas: [(Int, Int, Int)] = []
        for fi in visiveis {
            let f = faces[fi]
            for (a, b) in [(f.0, f.1), (f.1, f.2), (f.2, f.0)] where !arestas.contains(chave(b, a)) {
                novas.append((a, b, p))
            }
        }
        let remover = Set(visiveis)
        faces = faces.enumerated().filter { !remover.contains($0.offset) }.map { $0.element }
        faces.append(contentsOf: novas)
    }
    var saida: [UInt32] = []
    for f in faces { saida.append(contentsOf: [UInt32(f.0), UInt32(f.1), UInt32(f.2)]) }
    return saida
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
@MainActor @preconcurrency public class ShapeResource: Resource, Hashable, Sendable {
    nonisolated internal let _rkFormas: [_RKFormaPosta]
    nonisolated internal let _rkLimites: BoundingBox

    nonisolated internal init(_formas: [_RKFormaPosta]) {
        _rkFormas = _formas
        var caixa = BoundingBox()
        for f in _formas { caixa.formUnion(f.limites) }
        _rkLimites = caixa
    }

    nonisolated internal convenience init(_forma: _RKForma) {
        self.init(_formas: [_RKFormaPosta(forma: _forma, rotacao: simd_quatf(ix: 0, iy: 0, iz: 0, r: 1), translacao: .zero)])
    }

    nonisolated public var bounds: BoundingBox { _rkLimites }

    nonisolated public static func == (lhs: ShapeResource, rhs: ShapeResource) -> Bool { lhs === rhs }

    nonisolated public func hash(into hasher: inout Hasher) { hasher.combine(ObjectIdentifier(self)) }

    nonisolated public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }

    /// malha de visualização das formas (o que o RealityKit desenha na depuração de colisão)
    nonisolated internal func _rkPartesMalha() -> [MeshResource.Part] {
        var partes: [MeshResource.Part] = []
        for (k, f) in _rkFormas.enumerated() {
            var parte: MeshResource.Part
            switch f.forma {
            case .caixa(let h):
                parte = _rkPartesCaixa(meia: h, raios: .zero, dividirFaces: false)[0]
            case .esfera(let r):
                parte = _rkParteEsfera(raio: r, fatias: 24, pilhas: 16)
            case .capsula(let a, let r):
                let meio = Swift.max(0, a * 0.5 - r)
                parte = _rkParteEsfera(raio: r, fatias: 24, pilhas: 16, deslocTopo: meio, deslocBase: -meio)
            case .convexo(let pts, let tris), .malhaEstatica(let pts, let tris):
                parte = _rkParteTriangulos(pts, tris, id: "MeshPart")
            }
            parte.id = "MeshPart\(k)"
            parte.positions = MeshBuffer<SIMD3<Float>>(parte.positions.elements.map { f.ponto($0) })
            if let n = parte.normals {
                parte.normals = MeshBuffer<SIMD3<Float>>(n.elements.map { f.rotacao.act($0) })
            }
            partes.append(parte)
        }
        return partes
    }
}

/// pontos de uma malha no espaço do recurso (aplicando as instâncias)
internal func _rkPontosConteudo(_ c: MeshResource.Contents) -> (pontos: [SIMD3<Float>], triangulos: [UInt32]) {
    var pts: [SIMD3<Float>] = []
    var tris: [UInt32] = []
    var usos: [(simd_float4x4, MeshResource.Model)] = []
    if c.instances.isEmpty {
        for m in c.models { usos.append((_rkIdentidade4, m)) }
    } else {
        for inst in c.instances {
            if let m = c.models[inst.model] { usos.append((inst.transform, m)) }
        }
    }
    for (t, m) in usos {
        for p in m.parts {
            let base = UInt32(pts.count)
            for v in p.positions { pts.append(_rkAplicarPonto(t, v)) }
            if let idx = p.triangleIndices {
                for i in idx { tris.append(base + i) }
            }
        }
    }
    return (pts, tris)
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension ShapeResource {
    public static func __makeShapeResource(_ shapes: [ShapeResource]) -> ShapeResource {
        ShapeResource(_formas: shapes.flatMap { $0._rkFormas })
    }

    public func offsetBy(rotation: simd_quatf) -> ShapeResource {
        offsetBy(rotation: rotation, translation: .zero)
    }

    public func offsetBy(translation: SIMD3<Float>) -> ShapeResource {
        offsetBy(rotation: simd_quatf(ix: 0, iy: 0, iz: 0, r: 1), translation: translation)
    }

    /// a nova posição compõe por fora da que a forma já tinha
    public func offsetBy(rotation: simd_quatf = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1), translation: SIMD3<Float> = SIMD3<Float>()) -> ShapeResource {
        ShapeResource(_formas: _rkFormas.map { f in
            _RKFormaPosta(forma: f.forma, rotacao: (rotation * f.rotacao).normalized, translacao: rotation.act(f.translacao) + translation)
        })
    }

    public static func generateBox(size: SIMD3<Float>) -> ShapeResource {
        ShapeResource(_forma: .caixa(meia: SIMD3<Float>(Swift.abs(size.x), Swift.abs(size.y), Swift.abs(size.z)) * 0.5))
    }

    public static func generateBox(width: Float, height: Float, depth: Float) -> ShapeResource {
        generateBox(size: SIMD3<Float>(width, height, depth))
    }

    /// altura total (com as duas semiesferas), eixo Y
    public static func generateCapsule(height: Float, radius: Float) -> ShapeResource {
        let r = Swift.max(0, radius)
        return ShapeResource(_forma: .capsula(altura: Swift.max(height, 2 * r), raio: r))
    }

    public static func generateConvex(from points: [SIMD3<Float>]) -> ShapeResource {
        let tris = _rkCascoConvexo(points)
        return ShapeResource(_forma: .convexo(pontos: points, triangulos: tris))
    }

    public static func generateConvex(from mesh: MeshResource) -> ShapeResource {
        generateConvex(from: _rkPontosConteudo(mesh._rkConteudo).pontos)
    }

    public nonisolated static func generateConvex(from mesh: MeshResource) async throws -> ShapeResource {
        let conteudo = await MainActor.run { mesh._rkConteudo }
        let pontos = _rkPontosConteudo(conteudo).pontos
        let tris = _rkCascoConvexo(pontos)
        if tris.isEmpty { throw ShapeResourceError.convexPolyhedronGenerationFailed }
        return ShapeResource(_forma: .convexo(pontos: pontos, triangulos: tris))
    }

    public nonisolated static func generateConvex(from points: [SIMD3<Float>]) async throws -> ShapeResource {
        let tris = _rkCascoConvexo(points)
        if tris.isEmpty { throw ShapeResourceError.convexPolyhedronGenerationFailed }
        return ShapeResource(_forma: .convexo(pontos: points, triangulos: tris))
    }

    public static func generateSphere(radius: Float) -> ShapeResource {
        ShapeResource(_forma: .esfera(raio: Swift.max(0, radius)))
    }
}

public enum ShapeResourceError: LocalizedError {
    case staticMeshGenerationFailed
    case convexPolyhedronGenerationFailed

    public var errorDescription: String? {
        switch self {
        case .staticMeshGenerationFailed: return "Falha ao gerar a forma de malha estática."
        case .convexPolyhedronGenerationFailed: return "Falha ao gerar o poliedro convexo."
        }
    }
}

@available(macOS 13.0, *)
extension ShapeResource {
    public nonisolated static func generateStaticMesh(positions: [SIMD3<Float>], faceIndices: [UInt16]) async throws -> ShapeResource {
        guard !faceIndices.isEmpty, faceIndices.count % 3 == 0 else { throw ShapeResourceError.staticMeshGenerationFailed }
        for i in faceIndices where Int(i) >= positions.count { throw ShapeResourceError.staticMeshGenerationFailed }
        return ShapeResource(_forma: .malhaEstatica(pontos: positions, triangulos: faceIndices.map { UInt32($0) }))
    }
}

@available(macOS 13.0, *)
extension ShapeResource {
    public static func generateStaticMesh(from mesh: MeshResource) async throws -> ShapeResource {
        let (pts, tris) = _rkPontosConteudo(mesh._rkConteudo)
        guard !tris.isEmpty, tris.count % 3 == 0 else { throw ShapeResourceError.staticMeshGenerationFailed }
        return ShapeResource(_forma: .malhaEstatica(pontos: pts, triangulos: tris))
    }
}
