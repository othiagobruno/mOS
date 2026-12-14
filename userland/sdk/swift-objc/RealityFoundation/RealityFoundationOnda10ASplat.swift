// mOS — RealityFoundation, onda 10 (A): LowLevelBuffer (macOS 26) e os gaussian splats do macOS 27
// (GaussianSplatResource, GaussianSplatComponent, GaussianSplatEvents). Assinaturas do .swiftinterface do SDK; as
// regras de validação, as mensagens de erro e os padrões foram conferidos no RealityKit do macOS. O LowLevelBuffer
// guarda os bytes na memória do processo e entrega MTLBuffer do Metal do mOS (memória compartilhada) a quem pede pela
// GPU. Sem motor de renderização, o splat guarda os buffers e o estado de desenho; nada é rasterizado, e o
// RenderingChanged não é emitido (o macOS só o emite quando o renderizador muda a qualidade do splat).
import Foundation
import CoreGraphics
import Metal

// MARK: - LowLevelBuffer

public final class LowLevelBuffer {
    public struct Descriptor: Sendable {
        public var capacity: Int
        public var sizeMultiple: Int
        public init(capacity: Int, sizeMultiple: Int = 1) {
            self.capacity = capacity
            self.sizeMultiple = sizeMultiple
        }
    }

    public final let descriptor: LowLevelBuffer.Descriptor
    internal let _rkBytes: UnsafeMutableRawPointer
    internal var _rkUsados: Int
    internal let _rkTrava = _RKTrava()

    /// bytes em uso: começa na capacidade; um valor acima dela ou fora do múltiplo do descritor é ignorado (macOS)
    public final var bytesUsed: Int {
        get { _rkTrava.com { _rkUsados } }
        set {
            let m = Swift.max(1, descriptor.sizeMultiple)
            guard newValue >= 0, newValue <= descriptor.capacity, newValue % m == 0 else { return }
            _rkTrava.com { _rkUsados = newValue }
        }
    }

    /// o macOS só aceita capacidade potência de dois, múltipla de sizeMultiple
    public init(descriptor: LowLevelBuffer.Descriptor) throws {
        let c = descriptor.capacity
        let m = descriptor.sizeMultiple
        guard c > 0, c & (c - 1) == 0, m > 0, c % m == 0 else {
            throw _RKErro("ResourceError: capacidade de buffer inválida (\(c))")
        }
        self.descriptor = descriptor
        _rkBytes = UnsafeMutableRawPointer.allocate(byteCount: c, alignment: 16)
        _rkBytes.initializeMemory(as: UInt8.self, repeating: 0, count: c)
        _rkUsados = c
    }

    deinit { _rkBytes.deallocate() }

    /// os callbacks recebem a capacidade inteira, como no macOS
    public final func withUnsafeBytes(_ callback: (UnsafeRawBufferPointer) -> Void) {
        _rkTrava.com { callback(UnsafeRawBufferPointer(start: _rkBytes, count: descriptor.capacity)) }
    }

    public final func withUnsafeMutableBytes(_ callback: (UnsafeMutableRawBufferPointer) -> Void) {
        _rkTrava.com { callback(UnsafeMutableRawBufferPointer(start: _rkBytes, count: descriptor.capacity)) }
    }

    /// para quem reescreve tudo: o conteúdo anterior não é preservado
    public final func replaceUnsafeMutableBytes(_ callback: (UnsafeMutableRawBufferPointer) -> Void) {
        _rkTrava.com {
            _rkBytes.initializeMemory(as: UInt8.self, repeating: 0, count: descriptor.capacity)
            callback(UnsafeMutableRawBufferPointer(start: _rkBytes, count: descriptor.capacity))
        }
    }

    /// cópia do conteúdo num MTLBuffer do dispositivo do command buffer, para leitura na GPU
    public final func read(using commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        let n = descriptor.capacity
        let dev: any MTLDevice = commandBuffer.device
        let b: (any MTLBuffer)? = _rkTrava.com { dev.newBuffer(withBytes: _rkBytes, length: n, options: [] /* armazenamento compartilhado */) }
        guard let buf = b ?? dev.newBuffer(withLength: n, options: [] /* armazenamento compartilhado */) else {
            preconditionFailure("LowLevelBuffer: o dispositivo Metal não criou um buffer de \(n) bytes")
        }
        return buf
    }

    /// buffer que a GPU escreve; quando o command buffer termina, o conteúdo volta para este LowLevelBuffer
    public final func replace(using commandBuffer: any MTLCommandBuffer) -> any MTLBuffer {
        let n = descriptor.capacity
        let dev: any MTLDevice = commandBuffer.device
        guard let buf = dev.newBuffer(withLength: n, options: [] /* armazenamento compartilhado */) else {
            preconditionFailure("LowLevelBuffer: o dispositivo Metal não criou um buffer de \(n) bytes")
        }
        commandBuffer.addCompletedHandler { [self] _ in
            let origem: UnsafeMutableRawPointer = buf.contents()
            _rkTrava.com { _rkBytes.copyMemory(from: origem, byteCount: Swift.min(n, buf.length)) }
        }
        return buf
    }
}

// MARK: - GaussianSplatResource

public final class GaussianSplatResource {
    public enum SphericalHarmonicDegree: UInt8 {
        case zero
        case first
        case second
        case third
        public typealias RawValue = UInt8
    }

    public struct BufferDescriptor {
        public let buffer: LowLevelBuffer
        public let format: MTLAttributeFormat
        public let stride: Int
        public let offset: Int
        public init(buffer: LowLevelBuffer, format: MTLAttributeFormat, stride: Int, offset: Int) {
            self.buffer = buffer
            self.format = format
            self.stride = stride
            self.offset = offset
        }
    }

    public struct BufferResource {
        public let position: GaussianSplatResource.BufferDescriptor
        public let scale: GaussianSplatResource.BufferDescriptor
        public let rotation: GaussianSplatResource.BufferDescriptor
        public let opacity: GaussianSplatResource.BufferDescriptor
        public let sphericalHarmonics: GaussianSplatResource.BufferDescriptor
        public let count: Int
        public let degree: GaussianSplatResource.SphericalHarmonicDegree
    }

    public enum ActivationFunction {
        case identity
        case exponential
        case sigmoid
    }

    public enum ProjectionMode {
        case perspective
        case tangential
    }

    public enum SortingMode {
        case depth
        case distance
    }

    // padrões do macOS: identidade, projeção tangencial, ordem por profundidade, sRGB
    public final var scaleActivation: GaussianSplatResource.ActivationFunction = .identity
    public final var opacityActivation: GaussianSplatResource.ActivationFunction = .identity
    public final var projectionMode: GaussianSplatResource.ProjectionMode = .tangential
    public final var sortingMode: GaussianSplatResource.SortingMode = .depth
    public final var colorSpace: CGColorSpace = _rkEspacoSRGB()
    public final let bufferResource: GaussianSplatResource.BufferResource?

    public init(_ bufferResource: GaussianSplatResource.BufferResource) {
        self.bufferResource = bufferResource
    }
}

internal func _rkEspacoSRGB() -> CGColorSpace {
    if let c = CGColorSpace(name: CGColorSpace.sRGB) { return c }
    return CGColorSpaceCreateDeviceRGB()!.takeRetainedValue()
}

extension GaussianSplatResource.SphericalHarmonicDegree: Equatable {}
extension GaussianSplatResource.SphericalHarmonicDegree: Hashable {}
extension GaussianSplatResource.SphericalHarmonicDegree: RawRepresentable {}
extension GaussianSplatResource.ActivationFunction: Equatable {}
extension GaussianSplatResource.ActivationFunction: Hashable {}
extension GaussianSplatResource.ProjectionMode: Equatable {}
extension GaussianSplatResource.ProjectionMode: Hashable {}
extension GaussianSplatResource.SortingMode: Equatable {}
extension GaussianSplatResource.SortingMode: Hashable {}

extension GaussianSplatResource.SphericalHarmonicDegree {
    /// coeficientes por canal de cor: (grau + 1)²
    internal var _rkCoeficientes: Int { (Int(rawValue) + 1) * (Int(rawValue) + 1) }
}

extension GaussianSplatResource.BufferResource {
    /// mesmas checagens e mensagens do macOS: formato e passo da posição e tamanho de cada buffer
    @MainActor public init(count: Int, position: GaussianSplatResource.BufferDescriptor, scale: GaussianSplatResource.BufferDescriptor,
                           rotation: GaussianSplatResource.BufferDescriptor, opacity: GaussianSplatResource.BufferDescriptor,
                           sphericalHarmonics: (GaussianSplatResource.BufferDescriptor, GaussianSplatResource.SphericalHarmonicDegree)) throws {
        guard count >= 0 else { throw _RKErro("Splat count must not be negative") }
        guard position.format == .float3 else { throw _RKErro("Position buffer must be float3 format") }
        let itens: [(String, GaussianSplatResource.BufferDescriptor)] = [
            ("Position", position), ("Scale", scale), ("Rotation", rotation), ("Opacity", opacity),
            ("Spherical harmonics", sphericalHarmonics.0),
        ]
        for (nome, d) in itens {
            let bytes = _rkBytesDoFormatoBruto(d.format.rawValue)
            if bytes > 0, d.stride < bytes { throw _RKErro("\(nome) stride must be at least the format size") }
            guard d.offset >= 0, d.stride >= 0 else { throw _RKErro("\(nome) buffer is too small for provided count * stride, offset") }
            let (fim, estourou) = d.stride.multipliedReportingOverflow(by: count)
            if count > 0, estourou || fim + d.offset > d.buffer.bytesUsed {
                throw _RKErro("\(nome) buffer is too small for provided count * stride, offset")
            }
        }
        self.position = position
        self.scale = scale
        self.rotation = rotation
        self.opacity = opacity
        self.sphericalHarmonics = sphericalHarmonics.0
        self.count = count
        self.degree = sphericalHarmonics.1
    }
}

// MARK: - GaussianSplatComponent

public struct GaussianSplatComponent: Component {
    public var splatResource: GaussianSplatResource

    public init(_ res: GaussianSplatResource) { splatResource = res }

    @preconcurrency @MainActor public static func __fromCore(_ coreComponent: __ComponentRef) -> GaussianSplatComponent {
        _rkLerComponente(coreComponent, GaussianSplatComponent.self)
    }
    @preconcurrency @MainActor public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: GaussianSplatComponent.self) }
}

// MARK: - GaussianSplatEvents

public enum GaussianSplatEvents {
    public struct RenderingChanged: Event, Sendable {
        public enum Status: Int, Sendable {
            case normal
            case medium
            case low
            public typealias RawValue = Int
        }

        public let entity: Entity
        public let renderingStatus: GaussianSplatEvents.RenderingChanged.Status
        public let isRenderingLimited: Bool

        internal init(entity: Entity, renderingStatus: GaussianSplatEvents.RenderingChanged.Status, isRenderingLimited: Bool) {
            self.entity = entity
            self.renderingStatus = renderingStatus
            self.isRenderingLimited = isRenderingLimited
        }
    }
}

extension GaussianSplatEvents.RenderingChanged.Status: Equatable {}
extension GaussianSplatEvents.RenderingChanged.Status: Hashable {}
extension GaussianSplatEvents.RenderingChanged.Status: RawRepresentable {}
