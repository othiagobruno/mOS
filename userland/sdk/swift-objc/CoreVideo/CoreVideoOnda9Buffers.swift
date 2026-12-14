// mOS — overlay Swift do CoreVideo (onda 9): os protocolos de buffer (CVBufferRepresentable, CVImageBufferRepresentable,
// CVPixelBufferRepresentable), CVReadOnlyPixelBuffer, CVMutablePixelBuffer e o seu Pool (macOS 26/27), sobre o
// CVPixelBuffer/CVPixelBufferPool C do libSystem (corevideo.c, cv_onda7.c). A leitura dos planos trava o buffer só para
// leitura (kCVPixelBufferLock_ReadOnly) e a escrita sem a opção, como no CoreVideo do macOS; os códigos CVReturn de erro
// viram CVError.
import CoreGraphics
import Foundation

// ---------------------------------------------------------------------------------------------- protocolos

public protocol CVBufferRepresentable<Buffer>: ~Copyable {
    associatedtype Buffer: CVBuffer
    func withUnsafeBuffer<R: ~Copyable>(_ body: (Buffer) throws -> sending R) rethrows -> sending R
}

extension CVBufferRepresentable where Self: ~Copyable {
    @inlinable @inline(__always) internal var unsafeBuffer: Buffer {
        self.withUnsafeBuffer { $0 }
    }
}

public protocol CVImageBufferRepresentable: CVBufferRepresentable, ~Copyable {}

extension CVImageBufferRepresentable where Self: ~Copyable {
    public var encodedSize: CGSize { withUnsafeBuffer { CVImageBufferGetEncodedSize($0) } }
    public var displaySize: CGSize { withUnsafeBuffer { CVImageBufferGetDisplaySize($0) } }
    public var cleanRect: CGRect { withUnsafeBuffer { CVImageBufferGetCleanRect($0) } }
    public var originPosition: CVImageBufferOriginPosition {
        withUnsafeBuffer { CVImageBufferIsFlipped($0) ? .bottomLeft : .topLeft }
    }
    /// o espaço de cor do buffer, ou o do anexo CGColorSpace quando o buffer não tem um próprio
    public var colorSpace: CGColorSpace? {
        withUnsafeBuffer { b -> CGColorSpace? in
            if let c = CVImageBufferGetColorSpace(b) { return c }
            guard let o = CVBufferCopyAttachment(b, "CGColorSpace" as CFString, nil),
                  CFGetTypeID(o) == CGColorSpaceGetTypeID() else { return nil }
            return (o as AnyObject as! CGColorSpace)
        }
    }
}

public protocol CVPixelBufferRepresentable: CVImageBufferRepresentable, ~Copyable {}

/// os planos de um buffer travado: o plano único de um buffer não planar é o buffer inteiro
func _cvPlanos(_ b: CVPixelBuffer) -> [(CVPixelBufferPlaneProperties, UnsafeMutableRawPointer?)] {
    if !CVPixelBufferIsPlanar(b) {
        let p = CVPixelBufferPlaneProperties(size: CVImageSize(width: CVPixelBufferGetWidth(b), height: CVPixelBufferGetHeight(b)),
                                             bytesPerRow: CVPixelBufferGetBytesPerRow(b))
        return [(p, CVPixelBufferGetBaseAddress(b))]
    }
    return (0..<CVPixelBufferGetPlaneCount(b)).map { i in
        (CVPixelBufferPlaneProperties(size: CVImageSize(width: CVPixelBufferGetWidthOfPlane(b, i),
                                                        height: CVPixelBufferGetHeightOfPlane(b, i)),
                                      bytesPerRow: CVPixelBufferGetBytesPerRowOfPlane(b, i)),
         CVPixelBufferGetBaseAddressOfPlane(b, i))
    }
}

func _cvBytes(_ p: CVPixelBufferPlaneProperties, _ base: UnsafeMutableRawPointer?) -> UnsafeMutableRawBufferPointer {
    UnsafeMutableRawBufferPointer(start: base, count: base == nil ? 0 : p.bytesPerRow * p.size.height)
}

/// os atributos de criação de um buffer vivo (CVPixelBufferCopyCreationAttributes mais formato e tamanho do buffer)
func _cvAtributosDoBuffer(_ b: CVPixelBuffer) -> CVPixelBufferCreationAttributes {
    let d = _cvEntradas(CVPixelBufferCopyCreationAttributes(b) as NSDictionary)
    var bruto: [String: any Sendable] = d.mapValues { $0 as any Sendable }
    bruto[_CVChave.formato] = Int(CVPixelBufferGetPixelFormatType(b))
    bruto[_CVChave.largura] = CVPixelBufferGetWidth(b)
    bruto[_CVChave.altura] = CVPixelBufferGetHeight(b)
    if bruto[_CVChave.ioSurface] == nil && CVPixelBufferGetIOSurface(b) != nil { bruto[_CVChave.ioSurface] = NSDictionary() }
    var a = CVPixelBufferCreationAttributes(_criacao: _CVCriacao(bruto: bruto)!)
    a.legacyAttributes = d
    return a
}

extension CVPixelBufferRepresentable where Self: ~Copyable {
    public var creationAttributes: CVPixelBufferCreationAttributes { withUnsafeBuffer { _cvAtributosDoBuffer($0) } }
    public var pixelFormatType: CVPixelFormatType {
        withUnsafeBuffer { CVPixelFormatType(rawValue: CVPixelBufferGetPixelFormatType($0)) }
    }
    public var size: CVImageSize {
        withUnsafeBuffer { CVImageSize(width: CVPixelBufferGetWidth($0), height: CVPixelBufferGetHeight($0)) }
    }
    public var extendedPixels: CVPixelBufferPadding {
        withUnsafeBuffer { b in
            var l = 0, r = 0, t = 0, f = 0
            CVPixelBufferGetExtendedPixels(b, &l, &r, &t, &f)
            return CVPixelBufferPadding(left: l, right: r, top: t, bottom: f)
        }
    }
    /// 1 para um buffer não planar, como no macOS
    public var planeCount: Int { withUnsafeBuffer { CVPixelBufferIsPlanar($0) ? CVPixelBufferGetPlaneCount($0) : 1 } }
    public var isPlanar: Bool { withUnsafeBuffer { CVPixelBufferIsPlanar($0) } }
    public var planeProperties: [CVPixelBufferPlaneProperties] {
        withUnsafeBuffer { b in
            CVPixelBufferLockBaseAddress(b, CVPixelBufferLockFlags.readOnly.rawValue)
            defer { CVPixelBufferUnlockBaseAddress(b, CVPixelBufferLockFlags.readOnly.rawValue) }
            return _cvPlanos(b).map(\.0)
        }
    }

    public func accessUnsafeRawPlaneBytes<R>(
        _ block: ([(properties: CVPixelBufferPlaneProperties, bytes: UnsafeRawBufferPointer)]) throws -> sending R
    ) rethrows -> sending R {
        try withUnsafeBuffer { b in
            CVPixelBufferLockBaseAddress(b, CVPixelBufferLockFlags.readOnly.rawValue)
            defer { CVPixelBufferUnlockBaseAddress(b, CVPixelBufferLockFlags.readOnly.rawValue) }
            let planos = _cvPlanos(b).map { (properties: $0.0, bytes: UnsafeRawBufferPointer(_cvBytes($0.0, $0.1))) }
            return try block(planos)
        }
    }

    public func isCompatibleWith(_ attributes: CVPixelBufferCreationAttributes) -> Bool {
        isCompatibleWith(CVPixelBufferAttributes(attributes))
    }
    public func isCompatibleWith(_ attributes: CVPixelBufferAttributes) -> Bool {
        withUnsafeBuffer { CVPixelBufferIsCompatibleWithAttributes($0, _cvDicionarioCF(attributes.rawAttributes)) }
    }

    public func withUnsafeBackingIOSurfaceIfPresent<R>(_ block: (IOSurface) throws -> sending R) rethrows -> sending R? {
        try withUnsafeBuffer { b -> R? in
            guard let s = CVPixelBufferGetIOSurface(b) else { return nil }
            return try block(unsafeBitCast(s, to: IOSurface.self))
        }
    }
}

extension CVPixelBufferRepresentable where Self: ~Copyable {
    public typealias Attachments = CVAttachmentAccess<CVPixelBufferAttachmentKeyDefinitions>
    public var attachments: Attachments {
        CVAttachmentAccess(_buffer: withUnsafeBuffer { $0 })
    }
}

// ---------------------------------------------------------------------------------------------- buffer só de leitura

final public class CVReadOnlyPixelBuffer: CVPixelBufferRepresentable, Sendable {
    public typealias Buffer = CVPixelBuffer
    nonisolated(unsafe) let buffer: CVPixelBuffer

    public init(_ mutableBuffer: consuming CVMutablePixelBuffer) {
        buffer = mutableBuffer.buffer
    }
    public init(unsafeBuffer: sending CVPixelBuffer) {
        buffer = unsafeBuffer
    }

    public func withUnsafeBuffer<R: ~Copyable>(_ body: (CVPixelBuffer) throws -> sending R) rethrows -> sending R {
        try body(buffer)
    }
    @_disfavoredOverload
    public func withUnsafeBuffer<R>(_ body: (CVPixelBuffer) throws -> sending R) rethrows -> sending R {
        try body(buffer)
    }
}

// ---------------------------------------------------------------------------------------------- buffer mutável

public struct CVMutablePixelBuffer: ~Copyable, Sendable, CVPixelBufferRepresentable {
    public typealias Buffer = CVPixelBuffer
    nonisolated(unsafe) let buffer: CVPixelBuffer

    public init(unsafeBuffer: sending CVPixelBuffer) {
        buffer = unsafeBuffer
    }

    public init(_ attributes: CVPixelBufferCreationAttributes) throws {
        var d = CVPixelBufferAttributes(attributes).rawAttributes
        d[_CVChave.formato] = nil
        d[_CVChave.largura] = nil
        d[_CVChave.altura] = nil
        var saida: CVPixelBuffer?
        let st = CVPixelBufferCreate(nil, attributes.size.width, attributes.size.height, attributes.pixelFormatType.rawValue,
                                     _cvDicionarioCF(d), &saida)
        try CVError.check(st)
        guard let saida else { throw CVError.allocationFailed }
        buffer = saida
        _cvAplicarAnexos(saida, attributes.attachments)
    }

    /// um buffer sobre o IOSurface dado; falha se o IOSurface não tem o formato e o tamanho pedidos
    public init(unsafeBacking ioSurface: IOSurface, matching attributes: CVPixelBufferCreationAttributes) throws {
        var saida: CVPixelBuffer?
        let st = CVPixelBufferCreateWithIOSurface(nil, unsafeBitCast(ioSurface, to: IOSurfaceRef.self),
                                                  _cvDicionarioCF(CVPixelBufferAttributes(attributes).rawAttributes), &saida)
        try CVError.check(st)
        guard let saida else { throw CVError.allocationFailed }
        guard CVPixelBufferGetWidth(saida) == attributes.size.width, CVPixelBufferGetHeight(saida) == attributes.size.height,
              CVPixelBufferGetPixelFormatType(saida) == attributes.pixelFormatType.rawValue else {
            throw CVError.invalidPixelBufferAttributes
        }
        buffer = saida
        _cvAplicarAnexos(saida, attributes.attachments)
    }

    public func withUnsafeBuffer<R: ~Copyable>(_ body: (CVPixelBuffer) throws -> sending R) rethrows -> sending R {
        try body(buffer)
    }
    @_disfavoredOverload
    public func withUnsafeBuffer<R>(_ body: (CVPixelBuffer) throws -> sending R) rethrows -> sending R {
        try body(buffer)
    }

    public mutating func accessUnsafeMutableRawPlaneBytes<R>(
        _ block: ([(properties: CVPixelBufferPlaneProperties, bytes: UnsafeMutableRawBufferPointer)]) throws -> sending R
    ) rethrows -> sending R {
        CVPixelBufferLockBaseAddress(buffer, 0)
        defer { CVPixelBufferUnlockBaseAddress(buffer, 0) }
        let planos = _cvPlanos(buffer).map { (properties: $0.0, bytes: _cvBytes($0.0, $0.1)) }
        return try block(planos)
    }

    /// replica as bordas das linhas e colunas extras (CVPixelBufferFillExtendedPixels)
    @discardableResult
    public mutating func fillExtendedPixels() -> Bool {
        CVPixelBufferFillExtendedPixels(buffer) == kCVReturnSuccess
    }
}

func _cvAplicarAnexos(_ b: CVBuffer, _ c: CVAttachmentContainer<CVPixelBufferAttachmentKeyDefinitions>?) {
    guard let c else { return }
    for (k, v) in c.propagados { CVBufferSetAttachment(b, k as CFString, v as CFTypeRef, .shouldPropagate) }
    for (k, v) in c.naoPropagados { CVBufferSetAttachment(b, k as CFString, v as CFTypeRef, .shouldNotPropagate) }
}

extension CVMutablePixelBuffer {
    public var attachments: Attachments {
        _read { yield CVAttachmentAccess(_buffer: buffer) }
        _modify {
            var a = Attachments(_buffer: buffer)
            yield &a
        }
    }
}

// ---------------------------------------------------------------------------------------------- pool

extension CVMutablePixelBuffer {
    final public class Pool: Sendable {
        public struct Configuration: Equatable, Sendable {
            public var ageOutDuration: TimeInterval
            public var minimumBufferCount: Int
            public init(ageOutDuration: TimeInterval = 1, minimumBufferCount: Int = 0) {
                self.ageOutDuration = ageOutDuration
                self.minimumBufferCount = minimumBufferCount
            }
        }

        public struct AllocationAttributes: Equatable, Sendable {
            public var allocationThreshold: Int?
            public init(allocationThreshold: Int? = nil) {
                self.allocationThreshold = allocationThreshold
            }
        }

        nonisolated(unsafe) let pool: CVPixelBufferPool
        private let atributos: CVPixelBufferCreationAttributes

        public init(unsafePool: sending CVPixelBufferPool) {
            pool = unsafePool
            if let d = CVPixelBufferPoolGetPixelBufferAttributes(unsafePool),
               let a = CVPixelBufferCreationAttributes(
                   CVPixelBufferAttributes(rawAttributes: _cvEntradas(d as NSDictionary).mapValues { $0 as any Sendable })) {
                atributos = a
            } else {
                // um pool sem formato e tamanho nos atributos: lê os de um buffer dele
                var b: CVPixelBuffer?
                if CVPixelBufferPoolCreatePixelBuffer(nil, unsafePool, &b) == kCVReturnSuccess, let b {
                    atributos = _cvAtributosDoBuffer(b)
                } else {
                    atributos = CVPixelBufferCreationAttributes(pixelFormatType: CVPixelFormatType(rawValue: 0), size: .zero)
                }
            }
        }

        public init(pixelBufferAttributes attributes: CVPixelBufferCreationAttributes,
                    configuration: Configuration = .init()) throws {
            let doPool: [String: any Sendable] = ["MinimumBufferCount": configuration.minimumBufferCount,
                                                  "MaximumBufferAge": configuration.ageOutDuration]
            var saida: CVPixelBufferPool?
            let st = CVPixelBufferPoolCreate(nil, _cvDicionarioCF(doPool),
                                             _cvDicionarioCF(CVPixelBufferAttributes(attributes).rawAttributes), &saida)
            try CVError.check(st)
            guard let saida else { throw CVError.invalidPoolAttributes }
            pool = saida
            atributos = attributes
        }

        public var pixelBufferAttributes: CVPixelBufferCreationAttributes { atributos }

        public func makeMutablePixelBuffer(_ attributes: AllocationAttributes = .init()) throws -> CVMutablePixelBuffer {
            var saida: CVPixelBuffer?
            let st: CVReturn
            if let limite = attributes.allocationThreshold {
                let aux: [String: any Sendable] = ["BufferPoolAllocationThreshold": limite]
                st = CVPixelBufferPoolCreatePixelBufferWithAuxAttributes(nil, pool, _cvDicionarioCF(aux), &saida)
            } else {
                st = CVPixelBufferPoolCreatePixelBuffer(nil, pool, &saida)
            }
            try CVError.check(st)
            guard let saida else { throw CVError.poolAllocationFailed }
            _cvAplicarAnexos(saida, atributos.attachments)
            return CVMutablePixelBuffer(unsafeBuffer: saida)
        }

        /// agedOutOnly: só os buffers livres que passaram da idade; senão todos os livres (kCVPixelBufferPoolFlushExcessBuffers)
        public func flush(agedOutOnly: Bool = true) {
            CVPixelBufferPoolFlush(pool, agedOutOnly ? [] : CVPixelBufferPoolFlushFlags(rawValue: 1))
        }
    }
}
