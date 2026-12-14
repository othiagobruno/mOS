// mOS — RealityFoundation, onda 10 (A): deformação de malha do macOS 27 (MeshDeformer, MeshScope, MeshDeformationStack,
// MeshDeformerComponent, os parâmetros de CPU e GPU e os cinco deformadores do sistema). Assinaturas do .swiftinterface
// do SDK; os padrões, os nomes de tipo, as descrições e o formato do Codable foram conferidos no RealityKit do macOS.
// Sem o motor de renderização, quem roda a pilha é o próprio app (deform(parameter:)); os deformadores do sistema
// trabalham nos bytes dos buffers (o Metal do mOS é de memória compartilhada) e, sem esqueleto nem pesos de blend shape
// no parâmetro, deixam a malha na pose de repouso, como o RealityKit faz com uma pilha sem dados de animação.
import Foundation
import simd
import Metal

// MARK: - modo de execução e opções

public enum MeshDeformerExecutionMode: Sendable, Equatable, Codable, Hashable {
    case gpu
    case cpu
}

public struct MeshDeformerOptions: Sendable, Equatable, Codable {
    public enum Cadence: Sendable, Equatable, Codable, Hashable {
        case onDemand
        case everyFrame
    }

    public let cadence: MeshDeformerOptions.Cadence
    public let inputSpec: MeshDeformerVertexOptions
    public let outputSpec: MeshDeformerVertexOptions

    /// padrão do macOS: sob demanda, lendo e escrevendo só as posições
    public init() {
        cadence = .onDemand
        inputSpec = .positions
        outputSpec = .positions
    }

    public init(cadence: MeshDeformerOptions.Cadence, inputSpec: MeshDeformerVertexOptions, outputSpec: MeshDeformerVertexOptions) {
        self.cadence = cadence
        self.inputSpec = inputSpec
        self.outputSpec = outputSpec
    }
}

public struct MeshDeformerVertexOptions: OptionSet, Sendable, Equatable, Codable, Hashable {
    public typealias OptionStorage = UInt16
    public typealias RawValue = MeshDeformerVertexOptions.OptionStorage
    public typealias Element = MeshDeformerVertexOptions
    public typealias ArrayLiteralElement = MeshDeformerVertexOptions
    public var rawValue: MeshDeformerVertexOptions.OptionStorage
    public init(rawValue: MeshDeformerVertexOptions.RawValue) { self.rawValue = rawValue }

    // bits conferidos no macOS: posições = 1 ... uv7s = 2048; tangentFrame = normais | tangentes | bitangentes
    public static var positions: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 0) }
    public static var normals: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 1) }
    public static var tangents: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 2) }
    public static var bitangents: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 3) }
    public static var uvs: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 4) }
    public static var uv1s: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 5) }
    public static var uv2s: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 6) }
    public static var uv3s: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 7) }
    public static var uv4s: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 8) }
    public static var uv5s: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 9) }
    public static var uv6s: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 10) }
    public static var uv7s: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 1 << 11) }
    public static var tangentFrame: MeshDeformerVertexOptions { [.normals, .tangents, .bitangents] }
    public static var all: MeshDeformerVertexOptions { MeshDeformerVertexOptions(rawValue: 0x0FFF) }
}

// MARK: - parâmetro de deformação

public struct MeshDeformParameter<InputBuffer, OutputBuffer> {
    public struct VertexBuffers<Buffer> {
        public struct Data {
            public let buffer: Buffer
            public let format: MTLVertexFormat
            public let offset: Int
            public let stride: Int

            internal init(buffer: Buffer, format: MTLVertexFormat, offset: Int, stride: Int) {
                self.buffer = buffer
                self.format = format
                self.offset = offset
                self.stride = stride
            }
        }

        public let positions: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let normals: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let tangents: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let bitangents: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uvs: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uv1s: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uv2s: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uv3s: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uv4s: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uv5s: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uv6s: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let uv7s: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<Buffer>.Data?
        public let count: Int

        /// atributos na ordem dos bits de MeshDeformerVertexOptions
        internal init(_ atributos: [Data?], count: Int) {
            func a(_ i: Int) -> Data? { i < atributos.count ? atributos[i] : nil }
            positions = a(0); normals = a(1); tangents = a(2); bitangents = a(3)
            uvs = a(4); uv1s = a(5); uv2s = a(6); uv3s = a(7)
            uv4s = a(8); uv5s = a(9); uv6s = a(10); uv7s = a(11)
            self.count = count
        }

        internal var _rkAtributos: [Data?] {
            [positions, normals, tangents, bitangents, uvs, uv1s, uv2s, uv3s, uv4s, uv5s, uv6s, uv7s]
        }
    }

    public var inputBuffers: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<InputBuffer>
    public var outputBuffers: MeshDeformParameter<InputBuffer, OutputBuffer>.VertexBuffers<OutputBuffer>

    internal init(inputBuffers: VertexBuffers<InputBuffer>, outputBuffers: VertexBuffers<OutputBuffer>) {
        self.inputBuffers = inputBuffers
        self.outputBuffers = outputBuffers
    }
}

public typealias MeshDeformGPUBufferInput = MTLBuffer
public typealias MeshDeformGPUBufferOutput = MTLBuffer
public typealias MeshDeformCPUBufferInput = UnsafeBufferPointer<UInt8>
public typealias MeshDeformCPUBufferOutput = UnsafeMutableBufferPointer<UInt8>
public typealias MeshDeformParameterCPU = MeshDeformParameter<MeshDeformCPUBufferInput, MeshDeformCPUBufferOutput>
public typealias MeshDeformParametersCPU = [MeshDeformParameterCPU]
public typealias MeshDeformParameterGPU = MeshDeformParameter<any MTLBuffer, any MTLBuffer>
public typealias MeshDeformParametersGPU = [MeshDeformParameterGPU]

/// bytes de um elemento nos formatos do Metal (MTLVertexFormat e MTLAttributeFormat têm os mesmos valores brutos);
/// 0 para formato desconhecido
internal func _rkBytesDoFormatoBruto(_ r: UInt) -> Int {
    switch r {
    case 1, 4, 7, 10: return 2                       // (u)char2 (normalizado)
    case 2, 5, 8, 11: return 3                       // (u)char3
    case 3, 6, 9, 12, 42: return 4                   // (u)char4, uchar4 BGRA
    case 13, 16, 19, 22, 25: return 4                // (u)short2, half2
    case 14, 17, 20, 23, 26: return 6                // (u)short3, half3
    case 15, 18, 21, 24, 27: return 8                // (u)short4, half4
    case 28, 32, 36, 40, 41, 54, 55: return 4        // float, (u)int, 1010102, RG11B10, RGB9E5
    case 29, 33, 37: return 8                        // float2, (u)int2
    case 30, 34, 38: return 12                       // float3, (u)int3
    case 31, 35, 39: return 16                       // float4, (u)int4
    case 45, 46, 47, 48: return 1                    // (u)char
    case 49, 50, 51, 52, 53: return 2                // (u)short, half
    default: return 0
    }
}

internal func _rkBytesDoFormato(_ f: MTLVertexFormat) -> Int { _rkBytesDoFormatoBruto(f.rawValue) }

/// componentes float de um elemento (só os formatos float, que são os da malha do RealityKit)
internal func _rkComponentesFloat(_ f: MTLVertexFormat) -> Int {
    switch f {
    case .float: return 1
    case .float2: return 2
    case .float3: return 3
    case .float4: return 4
    default: return 0
    }
}

/// vista em bytes de um atributo de vértice (entrada ou saída), já com deslocamento e passo
internal struct _RKVistaVertices {
    let base: UnsafeRawPointer
    let saida: UnsafeMutableRawPointer?
    let tamanho: Int
    let formato: MTLVertexFormat
    let deslocamento: Int
    let passo: Int

    func elemento(_ i: Int) -> UnsafeRawPointer? {
        let o = deslocamento + i * passo
        let n = _rkBytesDoFormato(formato)
        guard n > 0, o >= 0, o + n <= tamanho else { return nil }
        return base + o
    }

    func elementoMutavel(_ i: Int) -> UnsafeMutableRawPointer? {
        guard let s = saida else { return nil }
        let o = deslocamento + i * passo
        let n = _rkBytesDoFormato(formato)
        guard n > 0, o >= 0, o + n <= tamanho else { return nil }
        return s + o
    }

    func lerVetor(_ i: Int) -> SIMD4<Float>? {
        guard let p = elemento(i) else { return nil }
        let k = _rkComponentesFloat(formato)
        guard k > 0 else { return nil }
        var v = SIMD4<Float>(0, 0, 0, 0)
        for c in 0..<k { v[c] = p.loadUnaligned(fromByteOffset: c * 4, as: Float.self) }
        return v
    }

    func gravarVetor(_ i: Int, _ v: SIMD4<Float>) {
        guard let p = elementoMutavel(i) else { return }
        let k = _rkComponentesFloat(formato)
        for c in 0..<k { p.storeBytes(of: v[c], toByteOffset: c * 4, as: Float.self) }
    }
}

internal extension MeshDeformParameter.VertexBuffers.Data where Buffer == MeshDeformCPUBufferInput {
    var _rkVista: _RKVistaVertices? {
        guard let b = buffer.baseAddress else { return nil }
        return _RKVistaVertices(base: UnsafeRawPointer(b), saida: nil, tamanho: buffer.count, formato: format,
                                deslocamento: offset, passo: stride)
    }
}

internal extension MeshDeformParameter.VertexBuffers.Data where Buffer == MeshDeformCPUBufferOutput {
    var _rkVista: _RKVistaVertices? {
        guard let b = buffer.baseAddress else { return nil }
        return _RKVistaVertices(base: UnsafeRawPointer(b), saida: UnsafeMutableRawPointer(b), tamanho: buffer.count,
                                formato: format, deslocamento: offset, passo: stride)
    }
}

/// copia um atributo de vértice da entrada para a saída, convertendo entre formatos float quando diferem
internal func _rkCopiarAtributo(_ e: _RKVistaVertices?, _ s: _RKVistaVertices?, _ n: Int, normalizar: Bool = false) {
    guard let e = e, let s = s else { return }
    let mesmo = e.formato == s.formato
    let bytes = _rkBytesDoFormato(e.formato)
    for i in 0..<n {
        if !normalizar, mesmo, let o = e.elemento(i), let d = s.elementoMutavel(i) {
            if o != UnsafeRawPointer(d) { d.copyMemory(from: o, byteCount: bytes) }
            continue
        }
        guard var v = e.lerVetor(i) else { continue }
        if normalizar {
            let xyz = SIMD3<Float>(v.x, v.y, v.z)
            let c = simd_length(xyz)
            if c > 0 { let u = xyz / c; v = SIMD4<Float>(u.x, u.y, u.z, v.w) }
        }
        s.gravarVetor(i, v)
    }
}

/// a deformação na CPU dos deformadores do sistema: copia os atributos pedidos e, se pedido, renormaliza o referencial
internal func _rkDeformarCPU(_ p: MeshDeformParameterCPU, renormalizar: Bool) {
    let ent = p.inputBuffers._rkAtributos
    let sai = p.outputBuffers._rkAtributos
    let n = Swift.min(p.inputBuffers.count, p.outputBuffers.count)
    for k in 0..<Swift.min(ent.count, sai.count) {
        // normais, tangentes e bitangentes são os bits 1–3
        _rkCopiarAtributo(ent[k]?._rkVista, sai[k]?._rkVista, n, normalizar: renormalizar && (1...3).contains(k))
    }
}

/// o mesmo para o parâmetro de GPU: o Metal do mOS guarda os buffers em memória compartilhada, então o trabalho vai
/// direto nos bytes de contents() e o codificador de compute fica sem comandos
internal func _rkDeformarGPU(_ p: MeshDeformParameterGPU, renormalizar: Bool) {
    func vista(_ d: MeshDeformParameterGPU.VertexBuffers<any MTLBuffer>.Data?, saida: Bool) -> _RKVistaVertices? {
        guard let d = d else { return nil }
        let c: UnsafeMutableRawPointer = d.buffer.contents()
        let escrita: UnsafeMutableRawPointer? = saida ? c : nil
        return _RKVistaVertices(base: UnsafeRawPointer(c), saida: escrita, tamanho: d.buffer.length,
                                formato: d.format, deslocamento: d.offset, passo: d.stride)
    }
    let ent = p.inputBuffers._rkAtributos
    let sai = p.outputBuffers._rkAtributos
    let n = Swift.min(p.inputBuffers.count, p.outputBuffers.count)
    for k in 0..<Swift.min(ent.count, sai.count) {
        _rkCopiarAtributo(vista(ent[k], saida: false), vista(sai[k], saida: true), n,
                          normalizar: renormalizar && (1...3).contains(k))
    }
}

// MARK: - MeshDeformer

public protocol MeshDeformer: Decodable, Encodable, Equatable, Sendable {
    static var mode: MeshDeformerExecutionMode { get }
    static var type: String { get }
    func deform(parameter: MeshDeformParameterGPU, encoder: any MTLComputeCommandEncoder)
    func deform(parameter: MeshDeformParameterCPU)
    func isDeformerEqual(other: any MeshDeformer) -> Bool
    var mode: MeshDeformerExecutionMode { get }
    var options: MeshDeformerOptions { get }
    var type: String { get }
}

extension MeshDeformer {
    /// padrão do macOS: GPU
    public static var mode: MeshDeformerExecutionMode { .gpu }
    public var mode: MeshDeformerExecutionMode { Self.mode }
    public var options: MeshDeformerOptions { MeshDeformerOptions() }
    public var type: String { Self.type }

    /// sem deformação própria na CPU, a saída recebe a entrada (a malha passa sem mudança por este estágio)
    public func deform(parameter: MeshDeformParameterCPU) {
        _rkDeformarCPU(parameter, renormalizar: false)
    }
}

// registro dos tipos de deformador, para o Codable da pilha (o JSON guarda o nome do tipo)
internal let _rkTravaDeformadores = _RKTrava()
nonisolated(unsafe) internal var _rkTiposDeformador: [String: any MeshDeformer.Type] = [
    BlendShapeDeformer.type: BlendShapeDeformer.self,
    BoundingBoxCalculator.type: BoundingBoxCalculator.self,
    SubdivisionSurfaceDeformer.type: SubdivisionSurfaceDeformer.self,
    RenormalizingDeformer.type: RenormalizingDeformer.self,
    SkinningDeformer.type: SkinningDeformer.self,
]

internal func _rkRegistrarDeformador(_ d: any MeshDeformer) {
    let t = Swift.type(of: d)
    _rkTravaDeformadores.com { if _rkTiposDeformador[t.type] == nil { _rkTiposDeformador[t.type] = t } }
}

internal func _rkTipoDeformador(_ nome: String) -> (any MeshDeformer.Type)? {
    _rkTravaDeformadores.com { _rkTiposDeformador[nome] }
}

// MARK: - deformadores do sistema

public struct BlendShapeDeformer: MeshDeformer {
    public init() {}
    public static var type: String { "BlendShapeDeformer" }
    public func isDeformerEqual(other: any MeshDeformer) -> Bool { (other as? BlendShapeDeformer) == self }
    /// sem pesos de blend shape no parâmetro, a malha fica no formato base
    public func deform(parameter: MeshDeformParameterGPU, encoder: any MTLComputeCommandEncoder) {
        _rkDeformarGPU(parameter, renormalizar: false)
    }
    public static func == (a: BlendShapeDeformer, b: BlendShapeDeformer) -> Bool { true }
    public func encode(to encoder: any Encoder) throws { _ = encoder.container(keyedBy: _RKChaveVazia.self) }
    public init(from decoder: any Decoder) throws { _ = try decoder.container(keyedBy: _RKChaveVazia.self) }
}

public struct BoundingBoxCalculator: MeshDeformer {
    public init() {}
    public static var type: String { "BoundingBoxCalculator" }
    public func isDeformerEqual(other: any MeshDeformer) -> Bool { (other as? BoundingBoxCalculator) == self }
    /// só mede (os limites servem ao recorte do motor de renderização): as posições passam sem mudança
    public func deform(parameter: MeshDeformParameterGPU, encoder: any MTLComputeCommandEncoder) {
        _rkDeformarGPU(parameter, renormalizar: false)
    }
    public static func == (a: BoundingBoxCalculator, b: BoundingBoxCalculator) -> Bool { true }
    public func encode(to encoder: any Encoder) throws { _ = encoder.container(keyedBy: _RKChaveVazia.self) }
    public init(from decoder: any Decoder) throws { _ = try decoder.container(keyedBy: _RKChaveVazia.self) }
}

public struct SubdivisionSurfaceDeformer: MeshDeformer {
    public init() {}
    public static var type: String { "SubdivisionSurfaceDeformer" }
    public func isDeformerEqual(other: any MeshDeformer) -> Bool { (other as? SubdivisionSurfaceDeformer) == self }
    /// a subdivisão muda a contagem de vértices, o que o parâmetro (mesmo count na entrada e na saída) não comporta:
    /// sai o nível 0, a malha de controle
    public func deform(parameter: MeshDeformParameterGPU, encoder: any MTLComputeCommandEncoder) {
        _rkDeformarGPU(parameter, renormalizar: false)
    }
    public static func == (a: SubdivisionSurfaceDeformer, b: SubdivisionSurfaceDeformer) -> Bool { true }
    public func encode(to encoder: any Encoder) throws { _ = encoder.container(keyedBy: _RKChaveVazia.self) }
    public init(from decoder: any Decoder) throws { _ = try decoder.container(keyedBy: _RKChaveVazia.self) }
}

public struct RenormalizingDeformer: MeshDeformer {
    public init() {}
    public static var type: String { "RenormalizingDeformer" }
    public func isDeformerEqual(other: any MeshDeformer) -> Bool { (other as? RenormalizingDeformer) == self }
    /// normais, tangentes e bitangentes voltam a ter comprimento 1
    public func deform(parameter: MeshDeformParameterGPU, encoder: any MTLComputeCommandEncoder) {
        _rkDeformarGPU(parameter, renormalizar: true)
    }
    public func deform(parameter: MeshDeformParameterCPU) {
        _rkDeformarCPU(parameter, renormalizar: true)
    }
    public static func == (a: RenormalizingDeformer, b: RenormalizingDeformer) -> Bool { true }
    public func encode(to encoder: any Encoder) throws { _ = encoder.container(keyedBy: _RKChaveVazia.self) }
    public init(from decoder: any Decoder) throws { _ = try decoder.container(keyedBy: _RKChaveVazia.self) }
}

public struct SkinningDeformer: MeshDeformer {
    public var skinsTangentFrame: Bool
    public init(skinsTangentFrame: Bool = false) { self.skinsTangentFrame = skinsTangentFrame }
    public static var type: String { "SkinningDeformer" }
    public func isDeformerEqual(other: any MeshDeformer) -> Bool { (other as? SkinningDeformer) == self }
    /// sem as matrizes das juntas no parâmetro, a malha fica na pose de ligação
    public func deform(parameter: MeshDeformParameterGPU, encoder: any MTLComputeCommandEncoder) {
        _rkDeformarGPU(parameter, renormalizar: skinsTangentFrame)
    }
    public static func == (a: SkinningDeformer, b: SkinningDeformer) -> Bool { a.skinsTangentFrame == b.skinsTangentFrame }
    private enum CodingKeys: String, CodingKey { case skinsTangentFrame }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(skinsTangentFrame, forKey: .skinsTangentFrame)
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        skinsTangentFrame = try c.decodeIfPresent(Bool.self, forKey: .skinsTangentFrame) ?? false
    }
}

internal struct _RKChaveVazia: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }
    init?(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { return nil }
}

// MARK: - MeshScope

public struct MeshScope: Sendable, Codable, Equatable, Hashable, CustomStringConvertible {
    internal enum _Tipo: String, Codable { case all, model, instance }
    internal let _tipo: _Tipo
    internal let _nome: String?
    internal let _parte: String?

    internal init(_tipo: _Tipo, nome: String?, parte: String?) {
        self._tipo = _tipo
        _nome = nome
        _parte = parte
    }

    public static var all: MeshScope { MeshScope(_tipo: .all, nome: nil, parte: nil) }
    public static func model(name: String, part: String? = nil) -> MeshScope { MeshScope(_tipo: .model, nome: name, parte: part) }
    public static func instance(name: String, part: String? = nil) -> MeshScope { MeshScope(_tipo: .instance, nome: name, parte: part) }

    public var isAll: Bool { _tipo == .all }
    public var isInstance: Bool { _tipo == .instance }
    public var isModel: Bool { _tipo == .model }

    /// formato do macOS: "all", "model: a, parts: b", "instance: x, all parts"
    public var description: String {
        switch _tipo {
        case .all: return "all"
        case .model, .instance:
            let p = _parte.map { "parts: \($0)" } ?? "all parts"
            return "\(_tipo.rawValue): \(_nome ?? ""), \(p)"
        }
    }

    private enum CodingKeys: String, CodingKey { case type, name, part }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        _tipo = try c.decode(_Tipo.self, forKey: .type)
        _nome = _tipo == .all ? nil : try c.decode(String.self, forKey: .name)
        _parte = _tipo == .all ? nil : try c.decodeIfPresent(String.self, forKey: .part)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(_tipo, forKey: .type)
        if _tipo != .all {
            try c.encode(_nome ?? "", forKey: .name)
            try c.encodeIfPresent(_parte, forKey: .part)
        }
    }

    public static func == (a: MeshScope, b: MeshScope) -> Bool {
        a._tipo == b._tipo && a._nome == b._nome && a._parte == b._parte
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_tipo)
        hasher.combine(_nome)
        hasher.combine(_parte)
    }

    /// o alvo cobre o modelo/instância e a parte dados?
    internal func _rkCobre(modelo: String?, instancia: String?, parte: String?) -> Bool {
        switch _tipo {
        case .all: return true
        case .model: return _nome == modelo && (_parte == nil || _parte == parte)
        case .instance: return _nome == instancia && (_parte == nil || _parte == parte)
        }
    }
}

// MARK: - pilha de deformação

public struct MeshDeformationStack: Sendable, Equatable, Codable {
    public var deformers: [any MeshDeformer] {
        didSet { for d in deformers { _rkRegistrarDeformador(d) } }
    }
    public var targets: [MeshScope]

    public init() {
        deformers = []
        targets = []
    }

    public init(deformers: [any MeshDeformer], targets: [MeshScope]) {
        for d in deformers { _rkRegistrarDeformador(d) }
        self.deformers = deformers
        self.targets = targets
    }

    public static func == (lhs: MeshDeformationStack, rhs: MeshDeformationStack) -> Bool {
        guard lhs.targets == rhs.targets, lhs.deformers.count == rhs.deformers.count else { return false }
        for (a, b) in zip(lhs.deformers, rhs.deformers) where !a.isDeformerEqual(other: b) { return false }
        return true
    }

    private enum CodingKeys: String, CodingKey { case deformers, targets }
    private enum ChavesDeformador: String, CodingKey { case type, deformer }

    /// formato do macOS: {"deformers":[{"type":"SkinningDeformer","deformer":{...}}],"targets":[{"type":"all"}]}
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        var lista = try c.nestedUnkeyedContainer(forKey: .deformers)
        var ds: [any MeshDeformer] = []
        while !lista.isAtEnd {
            let item = try lista.nestedContainer(keyedBy: ChavesDeformador.self)
            let nome = try item.decode(String.self, forKey: .type)
            guard let tipo = _rkTipoDeformador(nome) else {
                throw DecodingError.dataCorruptedError(forKey: .type, in: item,
                                                       debugDescription: "MeshDeformer de tipo desconhecido: \(nome)")
            }
            func ler<D: MeshDeformer>(_ t: D.Type) throws -> any MeshDeformer { try item.decode(t, forKey: .deformer) }
            ds.append(try ler(tipo))
        }
        deformers = ds
        targets = try c.decode([MeshScope].self, forKey: .targets)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        var lista = c.nestedUnkeyedContainer(forKey: .deformers)
        for d in deformers {
            _rkRegistrarDeformador(d)
            var item = lista.nestedContainer(keyedBy: ChavesDeformador.self)
            try item.encode(d.type, forKey: .type)
            func gravar<D: MeshDeformer>(_ x: D) throws { try item.encode(x, forKey: .deformer) }
            try gravar(d)
        }
        try c.encode(targets, forKey: .targets)
    }

    /// roda a pilha na CPU sobre um parâmetro: cada deformador lê a saída do anterior
    internal func _rkAplicar(_ p: MeshDeformParameterCPU) {
        for d in deformers { d.deform(parameter: p) }
    }
}

// MARK: - MeshDeformerComponent

public struct MeshDeformerComponent: Component, Sendable {
    internal var _rkPilhas: [MeshDeformationStack]

    public var deformations: [MeshDeformationStack] {
        get { _rkPilhas }
        set { _rkPilhas = newValue }
    }

    public init(from: [MeshDeformationStack]) throws {
        _rkPilhas = from
    }

    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: MeshDeformerComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static func __fromCore(_ coreComponent: __ComponentRef) -> MeshDeformerComponent {
        _rkLerComponente(coreComponent, MeshDeformerComponent.self)
    }

    /// pilhas que alcançam um modelo/instância/parte
    internal func _rkPilhas(modelo: String?, instancia: String?, parte: String?) -> [MeshDeformationStack] {
        _rkPilhas.filter { p in p.targets.contains { $0._rkCobre(modelo: modelo, instancia: instancia, parte: parte) } }
    }
}
