// mOS — RealityFoundation, onda 14: LowLevelMesh e LowLevelTexture (macOS 15), os tipos que o USDPlayer do
// _USDKit_RealityKit entrega (MeshData.descriptor/parts, TextureData.descriptor). Assinaturas do .swiftinterface do
// SDK. Medido no RealityKit do macOS 27: maxVertexBufferCount = 4; o descritor padrão tem índices uint32,
// allowsPrimitiveRestart falso e vertexBufferCount 1 (sem layouts) ou o maior bufferIndex + 1; o init recusa
// indexCapacity 0 e mais de 4 buffers de vértice; cada buffer tem vertexCapacity * bufferStride bytes (3 * 12 = 36) e
// o de índices indexCapacity * tamanho do índice (3 * 4 = 12); a parte padrão é triângulo, índice 0, material 0; a
// textura padrão é 2D, pixelFormat inválido (o init recusa), profundidade, mipmaps e camadas 1, uso desconhecido.
// Os bytes ficam na memória do processo, como no LowLevelBuffer (onda 10): read/replace entregam MTLBuffer do Metal
// do mOS. O swizzle do descritor de textura fica de fora: o Metal.h do mOS não tem o MTLTextureSwizzleChannels.
import Foundation
import Metal

// MARK: - LowLevelMesh

@available(macOS 15.0, iOS 18.0, visionOS 2.0, *)
@MainActor public class LowLevelMesh {
    public enum VertexSemantic: Sendable, Hashable {
        case position
        case color
        case normal
        case tangent
        case bitangent
        case uv0
        case uv1
        case uv2
        case uv3
        case uv4
        case uv5
        case uv6
        case uv7
        case unspecified
    }

    public struct Attribute: Sendable {
        public init(semantic: LowLevelMesh.VertexSemantic, format: MTLVertexFormat, layoutIndex: Int = 0, offset: Int) {
            self.semantic = semantic
            self.format = format
            self.layoutIndex = layoutIndex
            self.offset = offset
        }
        public var semantic: LowLevelMesh.VertexSemantic
        public var format: MTLVertexFormat
        public var offset: Int
        public var layoutIndex: Int
    }

    public struct Layout: Sendable {
        public init(bufferIndex: Int, bufferOffset: Int = 0, bufferStride: Int) {
            self.init(bufferIndex: bufferIndex, bufferOffset: bufferOffset, bufferStride: bufferStride,
                      stepFunction: .perVertex, stepRate: 1)
        }

        public init(bufferIndex: Int, bufferOffset: Int = 0, bufferStride: Int,
                    stepFunction: MTLVertexStepFunction = .perVertex, stepRate: Int = 1) {
            self.bufferIndex = bufferIndex
            self.bufferOffset = bufferOffset
            self.bufferStride = bufferStride
            self.stepFunction = stepFunction
            self.stepRate = stepRate
        }
        public var bufferIndex: Int
        public var bufferOffset: Int
        public var bufferStride: Int
        public var stepFunction: MTLVertexStepFunction
        public var stepRate: Int
    }

    public struct Descriptor: Sendable {
        public init(vertexCapacity: Int = 0, vertexAttributes: [LowLevelMesh.Attribute] = [Attribute](),
                    vertexLayouts: [LowLevelMesh.Layout] = [Layout](), indexCapacity: Int = 0,
                    indexType: MTLIndexType = MTLIndexType.uInt32) {
            self.init(vertexCapacity: vertexCapacity, vertexAttributes: vertexAttributes, vertexLayouts: vertexLayouts,
                      indexCapacity: indexCapacity, indexType: indexType, instanceCapacity: 0)
        }

        public init(vertexCapacity: Int = 0, vertexAttributes: [LowLevelMesh.Attribute] = [Attribute](),
                    vertexLayouts: [LowLevelMesh.Layout] = [Layout](), indexCapacity: Int = 0,
                    indexType: MTLIndexType = MTLIndexType.uInt32, instanceCapacity: Int = 0) {
            self.vertexCapacity = vertexCapacity
            self.vertexAttributes = vertexAttributes
            self._layouts = vertexLayouts
            self.indexCapacity = indexCapacity
            self.indexType = indexType
            self.instanceCapacity = instanceCapacity
            self.allowsPrimitiveRestart = false
        }

        public static let maxVertexBufferCount: Int = 4

        /// o maior bufferIndex dos layouts + 1; sem layouts, 1 (macOS)
        public var vertexBufferCount: Int { (_layouts.map(\.bufferIndex).max() ?? 0) + 1 }

        public var vertexCapacity: Int
        public var vertexAttributes: [LowLevelMesh.Attribute]
        internal var _layouts: [LowLevelMesh.Layout]
        public var vertexLayouts: [LowLevelMesh.Layout] {
            get { _layouts }
            set { _layouts = newValue }
        }
        public var indexCapacity: Int
        public var indexType: MTLIndexType
        public var instanceCapacity: Int
        public var allowsPrimitiveRestart: Bool

        /// bytes do buffer de vértices `indice`: o maior deslocamento + capacidade * passo entre os layouts dele
        internal func _bytesDoBuffer(_ indice: Int) -> Int {
            var n = 0
            for l in _layouts where l.bufferIndex == indice {
                n = Swift.max(n, Swift.max(0, l.bufferOffset) + Swift.max(0, vertexCapacity) * Swift.max(0, l.bufferStride))
            }
            return n
        }

        internal var _bytesDosIndices: Int {
            Swift.max(0, indexCapacity) * (indexType == .uInt16 ? 2 : 4)
        }
    }

    public struct Part: Sendable {
        public init(indexOffset: Int = 0, indexCount: Int = 0, topology: MTLPrimitiveType = .triangle,
                    materialIndex: Int = 0, bounds: BoundingBox) {
            self.indexOffset = indexOffset
            self.indexCount = indexCount
            self.topology = topology
            self.materialIndex = materialIndex
            self.bounds = bounds
        }
        public var indexOffset: Int
        public var indexCount: Int
        public var topology: MTLPrimitiveType
        public var materialIndex: Int
        public var bounds: BoundingBox
    }

    public struct PartsCollection {
        internal var _itens: [LowLevelMesh.Part] = []
    }

    final public let descriptor: LowLevelMesh.Descriptor
    internal var _rkBuffers: [UnsafeMutableRawBufferPointer]
    internal let _rkIndices: UnsafeMutableRawBufferPointer
    internal var _rkPartes = LowLevelMesh.PartsCollection()

    public var indexCapacity: Int { descriptor.indexCapacity }
    public var vertexCapacity: Int { descriptor.vertexCapacity }

    public var parts: LowLevelMesh.PartsCollection {
        _read { yield _rkPartes }
        _modify { yield &_rkPartes }
    }

    public init(descriptor: LowLevelMesh.Descriptor) throws {
        guard descriptor.indexCapacity > 0 else {
            throw _RKErro("ResourceError: invalid(indexCapacity: \(descriptor.indexCapacity))")
        }
        let nb = descriptor.vertexBufferCount
        guard nb <= LowLevelMesh.Descriptor.maxVertexBufferCount else {
            throw _RKErro("ResourceError: invalid(vertexBufferCount: \(nb))")
        }
        guard descriptor.vertexCapacity >= 0, descriptor.instanceCapacity >= 0 else {
            throw _RKErro("ResourceError: invalid(vertexCapacity: \(descriptor.vertexCapacity))")
        }
        self.descriptor = descriptor
        _rkBuffers = (0..<nb).map { i in
            let p = UnsafeMutableRawBufferPointer.allocate(byteCount: descriptor._bytesDoBuffer(i), alignment: 16)
            p.initializeMemory(as: UInt8.self, repeating: 0)
            return p
        }
        _rkIndices = UnsafeMutableRawBufferPointer.allocate(byteCount: descriptor._bytesDosIndices, alignment: 16)
        _rkIndices.initializeMemory(as: UInt8.self, repeating: 0)
    }

    deinit {
        for b in _rkBuffers { b.deallocate() }
        _rkIndices.deallocate()
    }

    internal func _buffer(_ index: Int) -> UnsafeMutableRawBufferPointer {
        precondition(index >= 0 && index < _rkBuffers.count, "LowLevelMesh: bufferIndex \(index) fora do descritor")
        return _rkBuffers[index]
    }

    public func withUnsafeBytes(bufferIndex: Int, _ callback: (UnsafeRawBufferPointer) -> Void) {
        callback(UnsafeRawBufferPointer(_buffer(bufferIndex)))
    }

    public func withUnsafeMutableBytes(bufferIndex: Int, _ callback: (UnsafeMutableRawBufferPointer) -> Void) {
        callback(_buffer(bufferIndex))
    }

    /// para quem reescreve tudo: o conteúdo anterior não é preservado
    public func replaceUnsafeMutableBytes(bufferIndex: Int, _ callback: (UnsafeMutableRawBufferPointer) -> Void) {
        let b = _buffer(bufferIndex)
        b.initializeMemory(as: UInt8.self, repeating: 0)
        callback(b)
    }

    public func withUnsafeIndices(_ callback: (UnsafeRawBufferPointer) -> Void) {
        callback(UnsafeRawBufferPointer(_rkIndices))
    }

    public func withUnsafeMutableIndices(_ callback: (UnsafeMutableRawBufferPointer) -> Void) {
        callback(_rkIndices)
    }

    public func replaceUnsafeMutableIndices(_ callback: (UnsafeMutableRawBufferPointer) -> Void) {
        _rkIndices.initializeMemory(as: UInt8.self, repeating: 0)
        callback(_rkIndices)
    }

    /// cópia do conteúdo num MTLBuffer do dispositivo do command buffer (memória compartilhada)
    internal func _rkLer(_ b: UnsafeMutableRawBufferPointer, _ commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        let n = Swift.max(1, b.count)
        let dev: any MTLDevice = commandBuffer.device
        let copia: (any MTLBuffer)? = b.baseAddress.flatMap { dev.newBuffer(withBytes: $0, length: b.count, options: []) }
        guard let buf = copia ?? dev.newBuffer(withLength: n, options: []) else {
            preconditionFailure("LowLevelMesh: o dispositivo Metal não criou um buffer de \(n) bytes")
        }
        return buf
    }

    /// buffer que a GPU escreve; quando o command buffer termina, o conteúdo volta para a malha
    internal func _rkTrocar(_ b: UnsafeMutableRawBufferPointer, _ commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        let n = Swift.max(1, b.count)
        let dev: any MTLDevice = commandBuffer.device
        guard let buf = dev.newBuffer(withLength: n, options: []) else {
            preconditionFailure("LowLevelMesh: o dispositivo Metal não criou um buffer de \(n) bytes")
        }
        let destino = _RKPonteiroBruto(b)
        commandBuffer.addCompletedHandler { _ in
            let origem: UnsafeMutableRawPointer = buf.contents()
            if let d = destino.p.baseAddress { d.copyMemory(from: origem, byteCount: Swift.min(destino.p.count, buf.length)) }
        }
        return buf
    }

    public func read(bufferIndex index: Int, using commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        _rkLer(_buffer(index), commandBuffer)
    }

    public func replace(bufferIndex index: Int, using commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        _rkTrocar(_buffer(index), commandBuffer)
    }

    public func readIndices(using commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        _rkLer(_rkIndices, commandBuffer)
    }

    public func replaceIndices(using commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        _rkTrocar(_rkIndices, commandBuffer)
    }
}

/// a memória da malha vive enquanto a malha vive; o handler do command buffer só escreve nela
internal struct _RKPonteiroBruto: @unchecked Sendable {
    let p: UnsafeMutableRawBufferPointer
    init(_ p: UnsafeMutableRawBufferPointer) { self.p = p }
}

@available(macOS 15.0, iOS 18.0, visionOS 2.0, *)
extension LowLevelMesh.PartsCollection: MutableCollection, RandomAccessCollection {
    public typealias Element = LowLevelMesh.Part
    public typealias Index = Int
    public var startIndex: Int { 0 }
    public var endIndex: Int { _itens.count }
    public var count: Int { _itens.count }
    public func index(after i: Int) -> Int { i + 1 }
    public subscript(position: LowLevelMesh.PartsCollection.Index) -> LowLevelMesh.Part {
        get { _itens[position] }
        set { _itens[position] = newValue }
    }
    public typealias Indices = Range<LowLevelMesh.PartsCollection.Index>
    public typealias Iterator = IndexingIterator<LowLevelMesh.PartsCollection>
    public typealias SubSequence = Slice<LowLevelMesh.PartsCollection>
}

@available(macOS 15.0, iOS 18.0, visionOS 2.0, *)
extension LowLevelMesh.PartsCollection {
    public mutating func append(_ newElement: LowLevelMesh.PartsCollection.Element) { _itens.append(newElement) }
    public mutating func append<S>(contentsOf newElements: S) where S: Sequence, S.Element == LowLevelMesh.Part {
        _itens.append(contentsOf: newElements)
    }
    public mutating func removeAll() { _itens.removeAll() }
    public mutating func replaceAll<S>(_ newElements: S) where S: Sequence, S.Element == LowLevelMesh.Part {
        _itens = Array(newElements)
    }
}

// MARK: - LowLevelTexture

@available(macOS 15.0, iOS 18.0, visionOS 2.0, *)
@MainActor public class LowLevelTexture {
    final public let descriptor: LowLevelTexture.Descriptor

    public struct Descriptor: Sendable {
        public init(textureType: MTLTextureType = .type2D, pixelFormat: MTLPixelFormat = .invalid, width: Int = 0,
                    height: Int = 0, depth: Int = 1, mipmapLevelCount: Int = 1, arrayLength: Int = 1,
                    textureUsage: MTLTextureUsage = [] /* .unknown */) {
            self.textureType = textureType
            self.pixelFormat = pixelFormat
            self.width = width
            self.height = height
            self.depth = depth
            self.mipmapLevelCount = mipmapLevelCount
            self.arrayLength = arrayLength
            self.textureUsage = textureUsage
        }
        public var textureType: MTLTextureType
        public var pixelFormat: MTLPixelFormat
        public var width: Int
        public var height: Int
        public var depth: Int
        public var mipmapLevelCount: Int
        public var arrayLength: Int
        public var textureUsage: MTLTextureUsage
    }

    /// o macOS recusa o formato inválido (invalidPixelFormat) e dimensões não positivas
    public init(descriptor: LowLevelTexture.Descriptor) throws {
        guard descriptor.pixelFormat != .invalid else {
            throw _RKErro("ResourceError: invalidPixelFormat(MTLPixelFormat)")
        }
        guard descriptor.width > 0, descriptor.height > 0, descriptor.depth > 0, descriptor.mipmapLevelCount > 0,
              descriptor.arrayLength > 0 else {
            throw _RKErro("ResourceError: invalid(width: \(descriptor.width), height: \(descriptor.height))")
        }
        self.descriptor = descriptor
    }
}
