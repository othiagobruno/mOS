// mOS — ARKit: âncoras e geometria (assinaturas do .swiftinterface do SDK). As âncoras são tipos de valor completos;
// no mOS nenhum provedor as publica (não há sensores), mas WorldAnchor e CameraRegionAnchor têm init público e todas
// comparam, descrevem e respondem às consultas de geometria sobre os próprios buffers.
import Foundation
import simd
import Metal

// ---------------------------------------------------------------- auxiliares

internal let _arIdentidade = matrix_identity_float4x4

internal func _arTexto(_ m: simd_float4x4) -> String {
    let c = [m.columns.0, m.columns.1, m.columns.2, m.columns.3]
    return "[" + c.map { "[\($0.x), \($0.y), \($0.z), \($0.w)]" }.joined(separator: ", ") + "]"
}

internal func _arMesmoBuffer(_ a: any MTLBuffer, _ b: any MTLBuffer) -> Bool { a === b }

// ---------------------------------------------------------------- DeviceAnchor

public struct DeviceAnchor: TrackableAnchor, @unchecked Sendable, _ARCarimbada {
    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _estado: TrackingState
    internal let _carimbo: TimeInterval

    internal init(id: UUID = UUID(), originFromAnchorTransform: simd_float4x4, trackingState: TrackingState, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _estado = trackingState; _carimbo = timestamp
    }

    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var isTracked: Bool { _estado == .tracked }
    public var trackingState: DeviceAnchor.TrackingState { _estado }
    public var description: String {
        "DeviceAnchor(id: \(_id), trackingState: \(_estado), originFromAnchorTransform: \(_arTexto(_transformada)))"
    }

    public enum TrackingState: CustomStringConvertible, Sendable {
        case untracked
        case orientationTracked
        case tracked
        public var description: String {
            switch self {
            case .untracked: return "untracked"
            case .orientationTracked: return "orientationTracked"
            case .tracked: return "tracked"
            }
        }
    }
    public typealias ID = UUID
}

// ---------------------------------------------------------------- WorldAnchor

public struct WorldAnchor: TrackableAnchor, @unchecked Sendable, _ARCarimbada {
    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _rastreada: Bool
    internal let _carimbo: TimeInterval

    public init(originFromAnchorTransform: simd_float4x4) {
        _id = UUID()
        _transformada = originFromAnchorTransform
        _rastreada = false                     // só fica rastreada depois que o provedor a localiza no mundo
        _carimbo = ProcessInfo.processInfo.systemUptime
    }

    public var isTracked: Bool { _rastreada }
    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var description: String {
        "WorldAnchor(id: \(_id), isTracked: \(_rastreada), originFromAnchorTransform: \(_arTexto(_transformada)))"
    }
    public typealias ID = UUID
}

extension WorldAnchor: Equatable {
    public static func == (lhs: WorldAnchor, rhs: WorldAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._rastreada == rhs._rastreada
    }
}

// ---------------------------------------------------------------- GeometrySource / GeometryElement

public struct GeometrySource: CustomStringConvertible, @unchecked Sendable {
    internal let _buffer: any MTLBuffer
    internal let _count: Int
    internal let _formato: MTLVertexFormat
    internal let _componentes: Int
    internal let _deslocamento: Int
    internal let _passo: Int

    internal init(buffer: any MTLBuffer, count: Int, format: MTLVertexFormat, componentsPerVector: Int, offset: Int, stride: Int) {
        _buffer = buffer; _count = count; _formato = format; _componentes = componentsPerVector
        _deslocamento = offset; _passo = stride
    }

    public var buffer: any MTLBuffer { _buffer }
    public var count: Int { _count }
    public var format: MTLVertexFormat { _formato }
    public var componentsPerVector: Int { _componentes }
    public var offset: Int { _deslocamento }
    public var stride: Int { _passo }
    public var description: String {
        "GeometrySource(count: \(_count), format: \(_formato.rawValue), componentsPerVector: \(_componentes), offset: \(_deslocamento), stride: \(_passo))"
    }

    /// o i-ésimo vetor de 3 floats (vértices e normais são .float3)
    internal func _vetor3(_ i: Int) -> SIMD3<Float> {
        let p = _buffer.contents().advanced(by: _deslocamento + i * _passo).assumingMemoryBound(to: Float.self)
        return SIMD3<Float>(p[0], p[1], p[2])
    }

    /// o i-ésimo valor de 1 byte (classificações por face são .uchar)
    internal func _byte(_ i: Int) -> UInt8 {
        _buffer.contents().advanced(by: _deslocamento + i * _passo).assumingMemoryBound(to: UInt8.self).pointee
    }
}

extension GeometrySource: Equatable {
    public static func == (lhs: GeometrySource, rhs: GeometrySource) -> Bool {
        _arMesmoBuffer(lhs._buffer, rhs._buffer) && lhs._count == rhs._count && lhs._formato == rhs._formato
            && lhs._componentes == rhs._componentes && lhs._deslocamento == rhs._deslocamento && lhs._passo == rhs._passo
    }
}

public struct GeometryElement: CustomStringConvertible, @unchecked Sendable {
    public enum Primitive: CustomStringConvertible, Sendable {
        case line
        case triangle
        public var indexCount: Int {
            switch self {
            case .line: return 2
            case .triangle: return 3
            }
        }
        public var description: String {
            switch self {
            case .line: return "line"
            case .triangle: return "triangle"
            }
        }
    }

    internal let _buffer: any MTLBuffer
    internal let _count: Int
    internal let _bytesPorIndice: Int
    internal let _primitiva: Primitive

    internal init(buffer: any MTLBuffer, count: Int, bytesPerIndex: Int, primitive: Primitive) {
        _buffer = buffer; _count = count; _bytesPorIndice = bytesPerIndex; _primitiva = primitive
    }

    public var buffer: any MTLBuffer { _buffer }
    public var count: Int { _count }
    public var bytesPerIndex: Int { _bytesPorIndice }
    public var primitive: GeometryElement.Primitive { _primitiva }
    public var description: String {
        "GeometryElement(count: \(_count), primitive: \(_primitiva), bytesPerIndex: \(_bytesPorIndice))"
    }

    /// os índices da primitiva `i` (2 ou 3), com índices de 2 ou 4 bytes
    internal func _indices(_ i: Int) -> [Int] {
        let n = _primitiva.indexCount
        let base = _buffer.contents().advanced(by: i * n * _bytesPorIndice)
        var r: [Int] = []
        r.reserveCapacity(n)
        for k in 0..<n {
            if _bytesPorIndice == 2 {
                r.append(Int(base.advanced(by: k * 2).assumingMemoryBound(to: UInt16.self).pointee))
            } else {
                r.append(Int(base.advanced(by: k * 4).assumingMemoryBound(to: UInt32.self).pointee))
            }
        }
        return r
    }
}

extension GeometryElement: Equatable {
    public static func == (lhs: GeometryElement, rhs: GeometryElement) -> Bool {
        _arMesmoBuffer(lhs._buffer, rhs._buffer) && lhs._count == rhs._count
            && lhs._bytesPorIndice == rhs._bytesPorIndice && lhs._primitiva == rhs._primitiva
    }
}

// ---------------------------------------------------------------- SurfaceClassification

public enum SurfaceClassification: Int, Sendable, CustomStringConvertible {
    case none
    case wall
    case floor
    case ceiling
    case table
    case seat
    case window
    case door
    case stairs
    case bed
    case cabinet
    case homeAppliance
    case tv
    case plant
    public var description: String {
        switch self {
        case .none: return "none"
        case .wall: return "wall"
        case .floor: return "floor"
        case .ceiling: return "ceiling"
        case .table: return "table"
        case .seat: return "seat"
        case .window: return "window"
        case .door: return "door"
        case .stairs: return "stairs"
        case .bed: return "bed"
        case .cabinet: return "cabinet"
        case .homeAppliance: return "homeAppliance"
        case .tv: return "tv"
        case .plant: return "plant"
        }
    }
}

// ---------------------------------------------------------------- MeshAnchor

public struct MeshAnchor: Anchor, @unchecked Sendable, _ARCarimbada {
    public enum MeshClassification: NSInteger, Sendable {
        case none
        case wall
        case floor
        case ceiling
        case table
        case seat
        case window
        case door
        case stairs
        case bed
        case cabinet
        case homeAppliance
        case tv
        case plant
    }

    public struct Geometry: CustomStringConvertible, @unchecked Sendable {
        internal let _vertices: GeometrySource
        internal let _normais: GeometrySource
        internal let _faces: GeometryElement
        internal let _classes: GeometrySource?

        internal init(vertices: GeometrySource, normals: GeometrySource, faces: GeometryElement, classifications: GeometrySource?) {
            _vertices = vertices; _normais = normals; _faces = faces; _classes = classifications
        }

        public var vertices: GeometrySource { _vertices }
        public var normals: GeometrySource { _normais }
        public var faces: GeometryElement { _faces }
        public var classifications: GeometrySource? { _classes }
        public var description: String {
            "MeshAnchor.Geometry(vertices: \(_vertices), normals: \(_normais), faces: \(_faces), classifications: \(_classes.map { $0.description } ?? "nil"))"
        }

        /// a submalha com as faces de uma classificação; nil se nenhuma face tem essa classe ou não há classificação
        internal func _filtrada(_ classe: Int) -> Geometry? {
            guard let cl = _classes, _faces._primitiva == .triangle else { return nil }
            var idx: [UInt32] = []
            for f in 0..<min(_faces._count, cl._count) where Int(cl._byte(f)) == classe {
                for i in _faces._indices(f) { idx.append(UInt32(i)) }
            }
            guard !idx.isEmpty else { return nil }
            let cls = [UInt8](repeating: UInt8(classe), count: idx.count / 3)
            guard let dev = _faces._buffer.device else { return nil }
            guard let bi = idx.withUnsafeBytes({ dev.newBuffer(withBytes: $0.baseAddress!, length: $0.count, options: []) }),
                  let bc = cls.withUnsafeBytes({ dev.newBuffer(withBytes: $0.baseAddress!, length: $0.count, options: []) })
            else { return nil }
            let faces = GeometryElement(buffer: bi, count: idx.count / 3, bytesPerIndex: 4, primitive: .triangle)
            let classes = GeometrySource(buffer: bc, count: cls.count, format: .uChar, componentsPerVector: 1, offset: 0, stride: 1)
            return Geometry(vertices: _vertices, normals: _normais, faces: faces, classifications: classes)
        }
    }

    internal let _id: UUID
    internal let _geometria: Geometry
    internal let _transformada: simd_float4x4
    internal let _carimbo: TimeInterval

    internal init(id: UUID, geometry: Geometry, originFromAnchorTransform: simd_float4x4, timestamp: TimeInterval) {
        _id = id; _geometria = geometry; _transformada = originFromAnchorTransform; _carimbo = timestamp
    }

    public var id: UUID { _id }
    public var geometry: MeshAnchor.Geometry { _geometria }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var description: String {
        "MeshAnchor(id: \(_id), originFromAnchorTransform: \(_arTexto(_transformada)), geometry: \(_geometria))"
    }
    public typealias ID = UUID
}

extension MeshAnchor: Equatable {
    public static func == (lhs: MeshAnchor, rhs: MeshAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._geometria == rhs._geometria
    }
}

extension MeshAnchor.Geometry: Equatable {
    public static func == (lhs: MeshAnchor.Geometry, rhs: MeshAnchor.Geometry) -> Bool {
        lhs._vertices == rhs._vertices && lhs._normais == rhs._normais && lhs._faces == rhs._faces && lhs._classes == rhs._classes
    }
}

// ---------------------------------------------------------------- PlaneAnchor

public struct PlaneAnchor: Anchor, @unchecked Sendable, _ARCarimbada {
    public struct Geometry: CustomStringConvertible, @unchecked Sendable {
        public struct Extent: CustomStringConvertible, @unchecked Sendable {
            internal let _largura: Float
            internal let _altura: Float
            internal let _transformada: simd_float4x4
            internal init(width: Float, height: Float, anchorFromExtentTransform: simd_float4x4) {
                _largura = width; _altura = height; _transformada = anchorFromExtentTransform
            }
            public var width: Float { _largura }
            public var height: Float { _altura }
            public var anchorFromExtentTransform: simd_float4x4 { _transformada }
            public var description: String {
                "Extent(width: \(_largura), height: \(_altura), anchorFromExtentTransform: \(_arTexto(_transformada)))"
            }
        }
        internal let _vertices: GeometrySource
        internal let _faces: GeometryElement
        internal let _extensao: Extent
        internal init(meshVertices: GeometrySource, meshFaces: GeometryElement, extent: Extent) {
            _vertices = meshVertices; _faces = meshFaces; _extensao = extent
        }
        public var meshVertices: GeometrySource { _vertices }
        public var meshFaces: GeometryElement { _faces }
        public var extent: PlaneAnchor.Geometry.Extent { _extensao }
        public var description: String {
            "PlaneAnchor.Geometry(meshVertices: \(_vertices), meshFaces: \(_faces), extent: \(_extensao))"
        }
    }

    public enum Alignment: CustomStringConvertible, Sendable {
        case horizontal
        case vertical
        case slanted
        public var description: String {
            switch self {
            case .horizontal: return "horizontal"
            case .vertical: return "vertical"
            case .slanted: return "slanted"
            }
        }
    }

    public enum Classification: CustomStringConvertible, Sendable {
        case notAvailable
        case undetermined
        case unknown
        case wall
        case floor
        case ceiling
        case table
        case seat
        case window
        case door
        public var description: String {
            switch self {
            case .notAvailable: return "notAvailable"
            case .undetermined: return "undetermined"
            case .unknown: return "unknown"
            case .wall: return "wall"
            case .floor: return "floor"
            case .ceiling: return "ceiling"
            case .table: return "table"
            case .seat: return "seat"
            case .window: return "window"
            case .door: return "door"
            }
        }
    }

    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _alinhamento: Alignment
    internal let _superficie: SurfaceClassification
    internal let _geometria: Geometry
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, alignment: Alignment,
                  surfaceClassification: SurfaceClassification, geometry: Geometry, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _alinhamento = alignment
        _superficie = surfaceClassification; _geometria = geometry; _carimbo = timestamp
    }

    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var alignment: PlaneAnchor.Alignment { _alinhamento }
    /// a classificação antiga, derivada da SurfaceClassification (as classes que ela não tem viram .unknown)
    public var classification: PlaneAnchor.Classification {
        switch _superficie {
        case .none: return .undetermined
        case .wall: return .wall
        case .floor: return .floor
        case .ceiling: return .ceiling
        case .table: return .table
        case .seat: return .seat
        case .window: return .window
        case .door: return .door
        default: return .unknown
        }
    }
    public var surfaceClassification: SurfaceClassification { _superficie }
    public var geometry: PlaneAnchor.Geometry { _geometria }
    public var description: String {
        "PlaneAnchor(id: \(_id), alignment: \(_alinhamento), surfaceClassification: \(_superficie), originFromAnchorTransform: \(_arTexto(_transformada)))"
    }
    public typealias ID = UUID
}

extension PlaneAnchor: Equatable {
    public static func == (lhs: PlaneAnchor, rhs: PlaneAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._alinhamento == rhs._alinhamento
            && lhs._superficie == rhs._superficie && lhs._geometria == rhs._geometria
    }
}
extension PlaneAnchor.Geometry: Equatable {
    public static func == (lhs: PlaneAnchor.Geometry, rhs: PlaneAnchor.Geometry) -> Bool {
        lhs._vertices == rhs._vertices && lhs._faces == rhs._faces && lhs._extensao == rhs._extensao
    }
}
extension PlaneAnchor.Geometry.Extent: Equatable {
    public static func == (lhs: PlaneAnchor.Geometry.Extent, rhs: PlaneAnchor.Geometry.Extent) -> Bool {
        lhs._largura == rhs._largura && lhs._altura == rhs._altura && lhs._transformada == rhs._transformada
    }
}

// ---------------------------------------------------------------- RoomAnchor

public struct RoomAnchor: Anchor, @unchecked Sendable, Equatable, _ARCarimbada {
    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _geometria: MeshAnchor.Geometry
    internal let _planos: [UUID]
    internal let _malhas: [UUID]
    internal let _atual: Bool
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, geometry: MeshAnchor.Geometry,
                  planeAnchorIDs: [UUID], meshAnchorIDs: [UUID], isCurrentRoom: Bool, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _geometria = geometry
        _planos = planeAnchorIDs; _malhas = meshAnchorIDs; _atual = isCurrentRoom; _carimbo = timestamp
    }

    public static func == (lhs: RoomAnchor, rhs: RoomAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._geometria == rhs._geometria
            && lhs._planos == rhs._planos && lhs._malhas == rhs._malhas && lhs._atual == rhs._atual
    }
    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var geometry: MeshAnchor.Geometry { _geometria }
    public var planeAnchorIDs: [UUID] { _planos }
    public var meshAnchorIDs: [UUID] { _malhas }
    public var isCurrentRoom: Bool { _atual }

    public func geometries(of classification: MeshAnchor.MeshClassification) -> [MeshAnchor.Geometry] {
        _geometria._filtrada(classification.rawValue).map { [$0] } ?? []
    }
    public func geometries(classifiedAs classification: SurfaceClassification) -> [MeshAnchor.Geometry] {
        _geometria._filtrada(classification.rawValue).map { [$0] } ?? []
    }

    /// o ponto (no espaço de origem) está dentro da malha fechada da sala? Raio em +x a partir do ponto, no espaço da
    /// âncora, contando as faces cruzadas (Möller–Trumbore): ímpar = dentro
    public func contains(_ point: SIMD3<Float>) -> Bool {
        let inv = _transformada.inverse
        let p4 = inv * SIMD4<Float>(point, 1)
        let o = SIMD3<Float>(p4.x, p4.y, p4.z)
        let d = SIMD3<Float>(1, 0, 0)
        let faces = _geometria._faces
        guard faces._primitiva == .triangle else { return false }
        var cruzamentos = 0
        for f in 0..<faces._count {
            let ix = faces._indices(f)
            let a = _geometria._vertices._vetor3(ix[0]), b = _geometria._vertices._vetor3(ix[1]), c = _geometria._vertices._vetor3(ix[2])
            let e1 = b - a, e2 = c - a
            let h = simd_cross(d, e2)
            let det = simd_dot(e1, h)
            if abs(det) < 1e-9 { continue }
            let invDet = 1 / det
            let s = o - a
            let u = invDet * simd_dot(s, h)
            if u < 0 || u > 1 { continue }
            let q = simd_cross(s, e1)
            let v = invDet * simd_dot(d, q)
            if v < 0 || u + v > 1 { continue }
            if invDet * simd_dot(e2, q) > 1e-6 { cruzamentos += 1 }
        }
        return cruzamentos % 2 == 1
    }

    public var description: String {
        "RoomAnchor(id: \(_id), isCurrentRoom: \(_atual), planeAnchorIDs: \(_planos.count), meshAnchorIDs: \(_malhas.count))"
    }
    public typealias ID = UUID
}

// ---------------------------------------------------------------- BarcodeAnchor

public struct BarcodeAnchor: Anchor, @unchecked Sendable, _ARCarimbada {
    public enum Symbology: CustomStringConvertible, Sendable {
        case aztec
        case codabar
        case code39
        case code39Checksum
        case code39FullAscii
        case code39FullAsciiChecksum
        case code93
        case code93i
        case code128
        case dataMatrix
        case ean8
        case ean13
        case gs1DataBar
        case gs1DataBarExpanded
        case gs1DataBarLimited
        case itf
        case itf14
        case itfChecksum
        case microPDF417
        case microQR
        case msiPlessey
        case pdf417
        case qr
        case upce
        public var description: String {
            switch self {
            case .aztec: return "aztec"
            case .codabar: return "codabar"
            case .code39: return "code39"
            case .code39Checksum: return "code39Checksum"
            case .code39FullAscii: return "code39FullAscii"
            case .code39FullAsciiChecksum: return "code39FullAsciiChecksum"
            case .code93: return "code93"
            case .code93i: return "code93i"
            case .code128: return "code128"
            case .dataMatrix: return "dataMatrix"
            case .ean8: return "ean8"
            case .ean13: return "ean13"
            case .gs1DataBar: return "gs1DataBar"
            case .gs1DataBarExpanded: return "gs1DataBarExpanded"
            case .gs1DataBarLimited: return "gs1DataBarLimited"
            case .itf: return "itf"
            case .itf14: return "itf14"
            case .itfChecksum: return "itfChecksum"
            case .microPDF417: return "microPDF417"
            case .microQR: return "microQR"
            case .msiPlessey: return "msiPlessey"
            case .pdf417: return "pdf417"
            case .qr: return "qr"
            case .upce: return "upce"
            }
        }
    }

    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _simbologia: Symbology
    internal let _dados: Data
    internal let _extensao: SIMD3<Float>
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, symbology: Symbology, payloadData: Data,
                  extent: SIMD3<Float>, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _simbologia = symbology; _dados = payloadData
        _extensao = extent; _carimbo = timestamp
    }

    public var symbology: BarcodeAnchor.Symbology { _simbologia }
    /// o conteúdo como texto, quando ele é UTF-8 válido
    public var payloadString: String? { String(data: _dados, encoding: .utf8) }
    public var payloadData: Data { _dados }
    public var extent: SIMD3<Float> { _extensao }
    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var description: String {
        "BarcodeAnchor(id: \(_id), symbology: \(_simbologia), payloadString: \(payloadString ?? "nil"), extent: \(_extensao))"
    }
    public typealias ID = UUID
}

// ---------------------------------------------------------------- CameraRegionAnchor

public struct CameraRegionAnchor: Anchor, @unchecked Sendable, Equatable, _ARCarimbada {
    public enum CameraEnhancement: CustomStringConvertible, Sendable {
        case stabilization
        case contrastAndVibrancy
        public var description: String {
            switch self {
            case .stabilization: return "stabilization"
            case .contrastAndVibrancy: return "contrastAndVibrancy"
            }
        }
    }

    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _largura: Float
    internal let _altura: Float
    internal let _realce: CameraEnhancement
    internal let _carimbo: TimeInterval

    public init(originFromAnchorTransform: simd_float4x4, width: Float, height: Float, cameraEnhancement: CameraRegionAnchor.CameraEnhancement) {
        _id = UUID(); _transformada = originFromAnchorTransform; _largura = width; _altura = height
        _realce = cameraEnhancement; _carimbo = ProcessInfo.processInfo.systemUptime
    }

    public static func == (lhs: CameraRegionAnchor, rhs: CameraRegionAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._largura == rhs._largura
            && lhs._altura == rhs._altura && lhs._realce == rhs._realce
    }
    public var id: UUID { _id }
    public var description: String {
        "CameraRegionAnchor(id: \(_id), width: \(_largura), height: \(_altura), cameraEnhancement: \(_realce))"
    }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var width: Float { _largura }
    public var height: Float { _altura }
    public var cameraEnhancement: CameraRegionAnchor.CameraEnhancement { _realce }
    public typealias ID = UUID
}

// ---------------------------------------------------------------- EnvironmentProbeAnchor

public struct EnvironmentProbeAnchor: Anchor, @unchecked Sendable, Equatable, _ARCarimbada {
    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _textura: (any MTLTexture)?
    internal let _escala: Float
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, environmentTexture: (any MTLTexture)?,
                  cameraScaleReference: Float, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _textura = environmentTexture
        _escala = cameraScaleReference; _carimbo = timestamp
    }

    public static func == (lhs: EnvironmentProbeAnchor, rhs: EnvironmentProbeAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._escala == rhs._escala
            && lhs._textura === rhs._textura
    }
    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var environmentTexture: (any MTLTexture)? { _textura }
    public var cameraScaleReference: Float { _escala }
    public var description: String {
        "EnvironmentProbeAnchor(id: \(_id), hasTexture: \(_textura != nil), cameraScaleReference: \(_escala))"
    }
    public typealias ID = UUID
}

// ---------------------------------------------------------------- ImageAnchor / ObjectAnchor

public struct ImageAnchor: TrackableAnchor, @unchecked Sendable, _ARCarimbada {
    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _escala: Float
    internal let _rastreada: Bool
    internal let _imagem: ReferenceImage
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, estimatedScaleFactor: Float, isTracked: Bool,
                  referenceImage: ReferenceImage, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _escala = estimatedScaleFactor
        _rastreada = isTracked; _imagem = referenceImage; _carimbo = timestamp
    }

    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var estimatedScaleFactor: Float { _escala }
    public var isTracked: Bool { _rastreada }
    public var referenceImage: ReferenceImage { _imagem }
    public var description: String {
        "ImageAnchor(id: \(_id), isTracked: \(_rastreada), referenceImage: \(_imagem), estimatedScaleFactor: \(_escala))"
    }
    public typealias ID = UUID
}

extension ImageAnchor: Equatable {
    public static func == (lhs: ImageAnchor, rhs: ImageAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._escala == rhs._escala
            && lhs._rastreada == rhs._rastreada && lhs._imagem == rhs._imagem
    }
}

public struct ObjectAnchor: TrackableAnchor, @unchecked Sendable, Equatable, _ARCarimbada {
    public static func == (lhs: ObjectAnchor, rhs: ObjectAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._rastreada == rhs._rastreada
            && lhs._objeto == rhs._objeto && lhs._caixa == rhs._caixa
    }

    public struct AxisAlignedBoundingBox: @unchecked Sendable, Equatable {
        internal let _min: SIMD3<Float>
        internal let _max: SIMD3<Float>
        internal init(min: SIMD3<Float>, max: SIMD3<Float>) { _min = min; _max = max }
        public static func == (lhs: AxisAlignedBoundingBox, rhs: AxisAlignedBoundingBox) -> Bool {
            lhs._min == rhs._min && lhs._max == rhs._max
        }
        public var min: SIMD3<Float> { _min }
        public var max: SIMD3<Float> { _max }
        public var center: SIMD3<Float> { (_min + _max) * 0.5 }
        public var extent: SIMD3<Float> { _max - _min }
    }

    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _rastreada: Bool
    internal let _objeto: ReferenceObject
    internal let _caixa: AxisAlignedBoundingBox
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, isTracked: Bool, referenceObject: ReferenceObject,
                  boundingBox: AxisAlignedBoundingBox, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _rastreada = isTracked; _objeto = referenceObject
        _caixa = boundingBox; _carimbo = timestamp
    }

    public var referenceObject: ReferenceObject { _objeto }
    public var boundingBox: ObjectAnchor.AxisAlignedBoundingBox { _caixa }
    public typealias ID = UUID
    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var isTracked: Bool { _rastreada }
    public var description: String {
        "ObjectAnchor(id: \(_id), isTracked: \(_rastreada), referenceObject: \(_objeto.name))"
    }
}

// ---------------------------------------------------------------- AccessoryAnchor

public struct AccessoryAnchor: TrackableAnchor, @unchecked Sendable, Equatable, _ARCarimbada {
    public static func == (lhs: AccessoryAnchor, rhs: AccessoryAnchor) -> Bool {
        lhs._id == rhs._id && lhs._transformada == rhs._transformada && lhs._estado == rhs._estado
            && lhs._acessorio == rhs._acessorio && lhs._mao == rhs._mao
            && lhs._velocidade == rhs._velocidade && lhs._angular == rhs._angular
    }

    public enum TrackingState: CustomStringConvertible {
        case untracked
        case orientationTracked
        case positionOrientationTracked
        case positionOrientationTrackedLowAccuracy
        public var description: String {
            switch self {
            case .untracked: return "untracked"
            case .orientationTracked: return "orientationTracked"
            case .positionOrientationTracked: return "positionOrientationTracked"
            case .positionOrientationTrackedLowAccuracy: return "positionOrientationTrackedLowAccuracy"
            }
        }
    }

    internal let _id: UUID
    internal let _transformada: simd_float4x4
    internal let _estado: TrackingState
    internal let _acessorio: Accessory
    internal let _mao: Accessory.Chirality?
    internal let _velocidade: SIMD3<Float>
    internal let _angular: SIMD3<Float>
    internal let _carimbo: TimeInterval

    internal init(id: UUID, originFromAnchorTransform: simd_float4x4, trackingState: TrackingState, accessory: Accessory,
                  heldChirality: Accessory.Chirality?, velocity: SIMD3<Float>, angularVelocity: SIMD3<Float>, timestamp: TimeInterval) {
        _id = id; _transformada = originFromAnchorTransform; _estado = trackingState; _acessorio = accessory
        _mao = heldChirality; _velocidade = velocity; _angular = angularVelocity; _carimbo = timestamp
    }

    public var id: UUID { _id }
    public var originFromAnchorTransform: simd_float4x4 { _transformada }
    public var isTracked: Bool { _estado != .untracked }
    public var trackingState: AccessoryAnchor.TrackingState { _estado }
    public var accessory: Accessory { _acessorio }
    public var heldChirality: Accessory.Chirality? { _mao }
    public var velocity: SIMD3<Float> { _velocidade }
    public var angularVelocity: SIMD3<Float> { _angular }
    public var description: String {
        "AccessoryAnchor(id: \(_id), accessory: \(_acessorio.name), trackingState: \(_estado))"
    }
    public typealias ID = UUID

    /// a âncora extrapolada para outro instante (velocidade linear e angular constantes)
    internal func _prevista(em t: TimeInterval) -> AccessoryAnchor {
        let dt = Float(t - _carimbo)
        var m = _transformada
        let ang = simd_length(_angular) * dt
        if ang > 0 {
            let r = simd_float4x4(simd_quatf(angle: ang, axis: simd_normalize(_angular)))
            m = simd_float4x4(columns: (r * m.columns.0, r * m.columns.1, r * m.columns.2, m.columns.3))
        }
        m.columns.3 += SIMD4<Float>(_velocidade * dt, 0)
        return AccessoryAnchor(id: _id, originFromAnchorTransform: m, trackingState: _estado, accessory: _acessorio,
                               heldChirality: _mao, velocity: _velocidade, angularVelocity: _angular, timestamp: t)
    }
}
