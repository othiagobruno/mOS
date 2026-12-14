// mOS — _USDKit_RealityKit, onda 14: o USDPlayer (macOS 27), o overlay cruzado USDKit + RealityKit. Assinaturas do
// .swiftinterface do SDK; o código é do mOS. O player percorre o palco do USDKit do mOS no instante pedido e entrega
// os dados prontos para LowLevelMesh/LowLevelTexture:
// - cada prim Mesh visível (visibility != invisible, purpose default/render) vira um MeshData: os polígonos de
//   faceVertexCounts/faceVertexIndices são triangulados em leque (orientation leftHanded inverte a ordem), com um
//   vértice por canto de face, num buffer intercalado de 32 bytes (posição float3, normal float3, uv0 float2); normais
//   de "normals" (por ponto ou por canto) ou, sem elas, a normal da face; uv de primvars:st (com :indices). Os
//   GeomSubset "materialBind" viram partes com material próprio; o resto da malha usa o material:binding do prim.
//   instanceTransforms tem a matriz local→mundo (produto dos xformOp até a raiz, sem conversão de eixo ou unidade).
// - UsdSkel: com skel:skeleton (ou formas de blend) a malha é deformable; SkinningData traz as transformações das
//   juntas no espaço do esqueleto (restTransforms ou a SkelAnimation no instante: translations e rotations; as escalas
//   half3 ficam em 1), as inversas das bindTransforms, os índices/pesos por vértice e a geomBindTransform;
//   BlendShapeData traz os pesos da animação e os deslocamentos por vértice; RenormalizationData traz os triângulos e,
//   para cada vértice, os triângulos que tocam o mesmo ponto (para recalcular normais depois da deformação).
// - materiais: o UsdPreviewSurface ligado a outputs:surface; assignedTextures dá, por entrada (diffuseColor,
//   normal...), a textura do UsdUVTexture conectado; as texturas são decodificadas pelo ImageIO do mOS em RGBA8.
// O primeiro update entrega tudo como adições; os seguintes, só o que mudou (nil quando nada mudou). O shaderGraph do
// MaterialData fica de fora: o mOS não tem o módulo ShaderGraph.
public import Foundation
public import Metal
public import RealityKit
public import RealityFoundation
public import USDKit
public import simd
import CoreGraphics
import ImageIO

// MARK: - erro

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
public struct USDRenderError: LocalizedError, Sendable {
    internal let _mensagem: String
    internal init(_ mensagem: String) { _mensagem = mensagem }
    public var errorDescription: String? { _mensagem }
}

// MARK: - USDPlayer

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
final public class USDPlayer {
    internal let _palco: USDStage
    internal let _familia: MTLGPUFamily
    internal var _proximoId: UInt64 = 1
    internal var _primeiro = true
    // estado do último quadro entregue, por caminho de prim (ou de arquivo, para texturas)
    internal var _malhas: [String: (id: MeshID, assinatura: _USDAssinaturaMalha)] = [:]
    internal var _materiais: [String: (id: MaterialID, texturas: [String: String])] = [:]
    internal var _texturas: [String: TextureID] = [:]
    internal var _deformacoes: [String: (id: DeformationID, assinatura: _USDAssinaturaDeformacao)] = [:]
    internal var _imagens: [TextureID: CGImage] = [:]
    internal var _cores: [MaterialID: _USDSuperficie] = [:]

    internal init(_palco: USDStage, familia: MTLGPUFamily) {
        self._palco = _palco
        self._familia = familia
    }

    convenience public init(stage: USDStage) {
        self.init(_palco: stage, familia: .apple1)
    }

    /// a família da GPU só escolhe formatos no macOS; o mOS entrega sempre RGBA8 e índices uint32
    convenience public init(stage: USDStage, gpuFamily: MTLGPUFamily) {
        self.init(_palco: stage, familia: gpuFamily)
    }

    deinit {}

    public struct FrameUpdate: ~Copyable {
        public let timeCode: USDStage.TimeCode
        public let meshAdditions: [USDPlayer.MeshID]
        public let materialAdditions: [USDPlayer.MaterialID]
        public let textureAdditions: [USDPlayer.TextureID]
        public let deformationAdditions: [USDPlayer.DeformationID]
        public let meshUpdates: [USDPlayer.MeshID]
        public let materialUpdates: [USDPlayer.MaterialID]
        public let deformationUpdates: [USDPlayer.DeformationID]
        public let meshRemovals: [USDPlayer.MeshID]
        public let materialRemovals: [USDPlayer.MaterialID]
        public let textureRemovals: [USDPlayer.TextureID]
        public let deformationRemovals: [USDPlayer.DeformationID]
        public let errors: [USDRenderError]

        internal var _malhasNovas: [USDPlayer.MeshID: USDPlayer.MeshData]
        internal var _malhasMudadas: [USDPlayer.MeshID: USDPlayer.MeshData.Update]
        internal var _materiaisNovos: [USDPlayer.MaterialID: USDPlayer.MaterialData]
        internal var _materiaisMudados: [USDPlayer.MaterialID: USDPlayer.MaterialData.Update]
        internal var _texturasNovas: [USDPlayer.TextureID: USDPlayer.TextureData]
        internal var _deformacoesNovas: [USDPlayer.DeformationID: USDPlayer.DeformationData]
        internal var _deformacoesMudadas: [USDPlayer.DeformationID: USDPlayer.DeformationData.Update]

        /// cada dado sai uma vez: a segunda chamada com o mesmo id devolve nil
        public mutating func takeMeshAddition(id: USDPlayer.MeshID) -> USDPlayer.MeshData? {
            _malhasNovas.removeValue(forKey: id)
        }
        public mutating func takeMeshUpdate(id: USDPlayer.MeshID) -> USDPlayer.MeshData.Update? {
            _malhasMudadas.removeValue(forKey: id)
        }
        public mutating func takeMaterialAddition(id: USDPlayer.MaterialID) -> USDPlayer.MaterialData? {
            _materiaisNovos.removeValue(forKey: id)
        }
        public mutating func takeMaterialUpdate(id: USDPlayer.MaterialID) -> USDPlayer.MaterialData.Update? {
            _materiaisMudados.removeValue(forKey: id)
        }
        public mutating func takeTextureAddition(id: USDPlayer.TextureID) -> USDPlayer.TextureData? {
            _texturasNovas.removeValue(forKey: id)
        }
        public mutating func takeDeformationAddition(id: USDPlayer.DeformationID) -> USDPlayer.DeformationData? {
            _deformacoesNovas.removeValue(forKey: id)
        }
        public mutating func takeDeformationUpdate(id: USDPlayer.DeformationID) -> USDPlayer.DeformationData.Update? {
            _deformacoesMudadas.removeValue(forKey: id)
        }
    }

    internal func _novoId() -> UInt64 {
        defer { _proximoId += 1 }
        return _proximoId
    }

    /// o quadro no instante pedido; nil quando nada mudou desde o quadro anterior
    final public func update(timeCode: USDStage.TimeCode) -> sending USDPlayer.FrameUpdate? {
        var erros: [USDRenderError] = []
        let extraidas = _USDExtrator(palco: _palco, tempo: timeCode).malhas(&erros)

        // materiais e texturas referenciados no quadro
        var caminhosMateriais: [String] = []
        for m in extraidas { for c in m.materiais where !c.isEmpty && !caminhosMateriais.contains(c) { caminhosMateriais.append(c) } }
        var superficies: [String: _USDSuperficie] = [:]
        for c in caminhosMateriais {
            superficies[c] = _USDExtrator(palco: _palco, tempo: timeCode).superficie(c, &erros)
        }
        var arquivos: [String] = []
        for c in caminhosMateriais { for a in superficies[c]!.texturas.values.sorted() where !arquivos.contains(a) { arquivos.append(a) } }

        var texNovas: [TextureID: TextureData] = [:], texAdicoes: [TextureID] = [], texRemocoes: [TextureID] = []
        for a in arquivos where _texturas[a] == nil {
            switch _USDImagem.carregar(arquivo: a) {
            case .success(let img):
                let id = TextureID(_n: _novoId())
                _texturas[a] = id
                _imagens[id] = img
                texNovas[id] = _USDImagem.dados(id: id, caminho: a, imagem: img)
                texAdicoes.append(id)
            case .failure(let e):
                erros.append(e)
            }
        }
        for (a, id) in _texturas where !arquivos.contains(a) {
            texRemocoes.append(id)
            _texturas[a] = nil
            _imagens[id] = nil
        }

        var matNovos: [MaterialID: MaterialData] = [:], matMudados: [MaterialID: MaterialData.Update] = [:]
        var matAdicoes: [MaterialID] = [], matAtualizacoes: [MaterialID] = [], matRemocoes: [MaterialID] = []
        var idsMaterial: [String: MaterialID] = [:]
        for c in caminhosMateriais {
            let s = superficies[c]!
            let atribuidas = s.texturas.compactMapValues { _texturas[$0] }
            let nomes = s.texturas
            if let antigo = _materiais[c] {
                idsMaterial[c] = antigo.id
                _cores[antigo.id] = s
                if antigo.texturas != nomes {
                    matMudados[antigo.id] = MaterialData.Update(id: antigo.id, assignedTextures: atribuidas)
                    matAtualizacoes.append(antigo.id)
                    _materiais[c] = (antigo.id, nomes)
                }
            } else {
                let id = MaterialID(_n: _novoId())
                idsMaterial[c] = id
                _cores[id] = s
                _materiais[c] = (id, nomes)
                matNovos[id] = MaterialData(id: id, primPath: c, assignedTextures: atribuidas)
                matAdicoes.append(id)
            }
        }
        for (c, v) in _materiais where idsMaterial[c] == nil {
            matRemocoes.append(v.id)
            _materiais[c] = nil
            _cores[v.id] = nil
        }

        var defNovas: [DeformationID: DeformationData] = [:], defMudadas: [DeformationID: DeformationData.Update] = [:]
        var defAdicoes: [DeformationID] = [], defAtualizacoes: [DeformationID] = [], defRemocoes: [DeformationID] = []
        var malNovas: [MeshID: MeshData] = [:], malMudadas: [MeshID: MeshData.Update] = [:]
        var malAdicoes: [MeshID] = [], malAtualizacoes: [MeshID] = [], malRemocoes: [MeshID] = []
        var vistas = Set<String>()

        for m in extraidas {
            vistas.insert(m.caminho)
            // deformação
            var tipo: MeshData.MeshType = .rigid
            if let d = m.deformacao {
                let ad = _USDAssinaturaDeformacao(d)
                if let antiga = _deformacoes[m.caminho] {
                    tipo = .deformable(antiga.id)
                    if antiga.assinatura != ad {
                        defMudadas[antiga.id] = d.atualizacao(id: antiga.id, desde: antiga.assinatura)
                        defAtualizacoes.append(antiga.id)
                        _deformacoes[m.caminho] = (antiga.id, ad)
                    }
                } else {
                    let id = DeformationID(_n: _novoId())
                    tipo = .deformable(id)
                    _deformacoes[m.caminho] = (id, ad)
                    defNovas[id] = d.dados(id: id)
                    defAdicoes.append(id)
                }
            } else if let antiga = _deformacoes[m.caminho] {
                defRemocoes.append(antiga.id)
                _deformacoes[m.caminho] = nil
            }

            let materiais = m.materiais.compactMap { idsMaterial[$0] }
            let am = _USDAssinaturaMalha(m, materiais: materiais, tipo: tipo)
            if let antiga = _malhas[m.caminho] {
                let a = antiga.assinatura
                guard a != am else { continue }
                malMudadas[antiga.id] = MeshData.Update(
                    id: antiga.id,
                    parts: a.partes == am.partes ? nil : m.partes,
                    indexData: a.indices == am.indices ? nil : am.indices,
                    vertexData: a.vertices == am.vertices ? nil : [am.vertices],
                    instanceTransforms: a.mundo == am.mundo ? nil : [m.mundo],
                    assignedMaterials: a.materiais == am.materiais ? nil : materiais,
                    meshType: a.tipo == am.tipo ? nil : tipo)
                malAtualizacoes.append(antiga.id)
                _malhas[m.caminho] = (antiga.id, am)
            } else {
                let id = MeshID(_n: _novoId())
                _malhas[m.caminho] = (id, am)
                malNovas[id] = MeshData(id: id, primPath: m.caminho, descriptor: m.descritor, parts: m.partes,
                                        indexData: am.indices, vertexData: [am.vertices], instanceTransforms: [m.mundo],
                                        assignedMaterials: materiais, meshType: tipo)
                malAdicoes.append(id)
            }
        }
        for (c, v) in _malhas where !vistas.contains(c) {
            malRemocoes.append(v.id)
            _malhas[c] = nil
            if let d = _deformacoes[c] {
                defRemocoes.append(d.id)
                _deformacoes[c] = nil
            }
        }

        let houveMudanca = !(malAdicoes.isEmpty && malAtualizacoes.isEmpty && malRemocoes.isEmpty
            && matAdicoes.isEmpty && matAtualizacoes.isEmpty && matRemocoes.isEmpty
            && texAdicoes.isEmpty && texRemocoes.isEmpty
            && defAdicoes.isEmpty && defAtualizacoes.isEmpty && defRemocoes.isEmpty && erros.isEmpty)
        guard houveMudanca || _primeiro else { return nil }
        _primeiro = false
        return FrameUpdate(timeCode: timeCode,
                           meshAdditions: malAdicoes, materialAdditions: matAdicoes, textureAdditions: texAdicoes,
                           deformationAdditions: defAdicoes, meshUpdates: malAtualizacoes,
                           materialUpdates: matAtualizacoes, deformationUpdates: defAtualizacoes,
                           meshRemovals: malRemocoes, materialRemovals: matRemocoes, textureRemovals: texRemocoes,
                           deformationRemovals: defRemocoes, errors: erros,
                           _malhasNovas: malNovas, _malhasMudadas: malMudadas, _materiaisNovos: matNovos,
                           _materiaisMudados: matMudados, _texturasNovas: texNovas, _deformacoesNovas: defNovas,
                           _deformacoesMudadas: defMudadas)
    }

    /// a imagem de iluminação do ambiente vem pronta do app (PNG, JPEG, HEIC, EXR...); vira uma textura RGBA8
    final public func importCustomIBLTexture(data: Data) throws -> USDPlayer.TextureData {
        guard let img = _USDImagem.decodificar(data) else {
            throw USDRenderError("importCustomIBLTexture: os dados não são uma imagem que o ImageIO decodifique")
        }
        let id = TextureID(_n: _novoId())
        _imagens[id] = img
        return _USDImagem.dados(id: id, caminho: "", imagem: img)
    }
}

// MARK: - dados de deformação

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer {
    public struct DeformationData: Sendable {
        public let id: USDPlayer.DeformationID

        public struct SkinningData: Sendable {
            public let influencePerVertexCount: UInt8
            public let jointTransforms: [simd_float4x4]
            public let inverseBindPoses: [simd_float4x4]
            public let influenceJointIndices: [UInt32]
            public let influenceWeights: [Float]
            public let geometryBindTransform: simd_float4x4

            public struct Update: Sendable {
                public let jointTransforms: [simd_float4x4]?
                public let inverseBindPoses: [simd_float4x4]?
                public let influenceJointIndices: [UInt32]?
                public let influenceWeights: [Float]?
                public let geometryBindTransform: simd_float4x4?
            }
        }

        public struct BlendShapeData: Sendable {
            public let weights: [Float]
            public let positionOffsets: [[SIMD3<Float>]]

            public struct Update: Sendable {
                public let weights: [Float]?
                public let positionOffsets: [[SIMD3<Float>]]?
            }
        }

        public struct RenormalizationData: Sendable {
            public let vertexIndicesPerTriangle: [UInt32]
            public let vertexAdjacencies: [UInt32]
            public let vertexAdjacencyEndIndices: [UInt32]

            public struct Update: Sendable {
                public let vertexIndicesPerTriangle: [UInt32]?
                public let vertexAdjacencies: [UInt32]?
                public let vertexAdjacencyEndIndices: [UInt32]?
            }
        }

        public let skinning: USDPlayer.DeformationData.SkinningData?
        public let blendShapes: USDPlayer.DeformationData.BlendShapeData?
        public let renormalization: USDPlayer.DeformationData.RenormalizationData?

        public struct Update: Sendable {
            public let id: USDPlayer.DeformationID
            public let skinning: USDPlayer.DeformationData.SkinningData.Update?
            public let blendShapes: USDPlayer.DeformationData.BlendShapeData.Update?
            public let renormalization: USDPlayer.DeformationData.RenormalizationData.Update?
        }
    }
}

// MARK: - identificadores, malha, material, textura

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer {
    public struct MeshID {
        internal let _n: UInt64
        public var description: String { "MeshID(\(_n))" }
        public static func == (a: USDPlayer.MeshID, b: USDPlayer.MeshID) -> Bool { a._n == b._n }
        public func hash(into hasher: inout Hasher) { hasher.combine(_n) }
        public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
    }

    public struct MaterialID {
        internal let _n: UInt64
        public var description: String { "MaterialID(\(_n))" }
        public static func == (a: USDPlayer.MaterialID, b: USDPlayer.MaterialID) -> Bool { a._n == b._n }
        public func hash(into hasher: inout Hasher) { hasher.combine(_n) }
        public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
    }

    public struct TextureID {
        internal let _n: UInt64
        public var description: String { "TextureID(\(_n))" }
        public static func == (a: USDPlayer.TextureID, b: USDPlayer.TextureID) -> Bool { a._n == b._n }
        public func hash(into hasher: inout Hasher) { hasher.combine(_n) }
        public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
    }

    public struct DeformationID {
        internal let _n: UInt64
        public var description: String { "DeformationID(\(_n))" }
        public static func == (a: USDPlayer.DeformationID, b: USDPlayer.DeformationID) -> Bool { a._n == b._n }
        public func hash(into hasher: inout Hasher) { hasher.combine(_n) }
        public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
    }

    public struct MeshData: Sendable {
        public let id: USDPlayer.MeshID
        public let primPath: String
        public let descriptor: LowLevelMesh.Descriptor
        public let parts: [LowLevelMesh.Part]
        public let indexData: Data
        public let vertexData: [Data]
        public let instanceTransforms: [simd_float4x4]
        public let assignedMaterials: [USDPlayer.MaterialID]
        public let meshType: USDPlayer.MeshData.MeshType

        public enum MeshType: Sendable {
            case rigid
            case deformable(USDPlayer.DeformationID)
        }

        public struct Update: Sendable {
            public let id: USDPlayer.MeshID
            public let parts: [LowLevelMesh.Part]?
            public let indexData: Data?
            public let vertexData: [Data]?
            public let instanceTransforms: [simd_float4x4]?
            public let assignedMaterials: [USDPlayer.MaterialID]?
            public let meshType: USDPlayer.MeshData.MeshType?
        }
    }

    public struct MaterialData: Sendable {
        public let id: USDPlayer.MaterialID
        public let primPath: String
        public let assignedTextures: [String: USDPlayer.TextureID]

        public struct Update: Sendable {
            public let id: USDPlayer.MaterialID
            public let assignedTextures: [String: USDPlayer.TextureID]?
        }
    }

    public struct TextureLevelInfo: Sendable {
        public let dataOffset: Int
        public let byteCountPerRow: Int
        public let byteCountPerImage: Int
    }

    public struct TextureData: Sendable {
        public let id: USDPlayer.TextureID
        public let assetPath: String
        public let descriptor: LowLevelTexture.Descriptor
        public let layout: [USDPlayer.TextureLevelInfo]
        public let data: Data
    }
}

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.MeshID: CustomStringConvertible {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.MeshID: Sendable {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.MeshID: Hashable {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.MaterialID: CustomStringConvertible {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.MaterialID: Sendable {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.MaterialID: Hashable {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.TextureID: CustomStringConvertible {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.TextureID: Sendable {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.TextureID: Hashable {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.DeformationID: CustomStringConvertible {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.DeformationID: Sendable {}
@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDPlayer.DeformationID: Hashable {}

// MARK: - assinaturas (o que comparar entre quadros)

internal struct _USDAssinaturaMalha: Equatable {
    var vertices: Data
    var indices: Data
    var partes: [[Int]]
    var mundo: [Float]
    var materiais: [UInt64]
    var tipo: UInt64

    @available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
    init(_ m: _USDMalhaExtraida, materiais: [USDPlayer.MaterialID], tipo: USDPlayer.MeshData.MeshType) {
        vertices = m.vertices
        indices = m.indices
        partes = m.partes.map { [$0.indexOffset, $0.indexCount, $0.materialIndex] }
        mundo = (0..<4).flatMap { c in (0..<4).map { r in m.mundo[c][r] } }
        self.materiais = materiais.map(\._n)
        switch tipo {
        case .rigid: self.tipo = 0
        case .deformable(let d): self.tipo = d._n
        }
    }
}

internal struct _USDAssinaturaDeformacao: Equatable {
    var juntas: [Float]
    var inversas: [Float]
    var indices: [UInt32]
    var pesos: [Float]
    var geom: [Float]
    var pesosForma: [Float]
    var deslocamentos: [[Float]]
    var triangulos: [UInt32]

    init(_ d: _USDDeformacaoExtraida) {
        func plano(_ m: [simd_float4x4]) -> [Float] { m.flatMap { x in (0..<4).flatMap { c in (0..<4).map { r in x[c][r] } } } }
        juntas = plano(d.juntas)
        inversas = plano(d.inversas)
        indices = d.indicesJuntas
        pesos = d.pesos
        geom = d.temPele ? plano([d.geomBind]) : []
        pesosForma = d.pesosForma
        deslocamentos = d.deslocamentos.map { $0.flatMap { [$0.x, $0.y, $0.z] } }
        triangulos = d.triangulos
    }
}

// MARK: - extração do palco

internal struct _USDParte {
    var indexOffset: Int
    var indexCount: Int
    var materialIndex: Int
    var minimo: SIMD3<Float>
    var maximo: SIMD3<Float>
}

internal struct _USDMalhaExtraida {
    var caminho: String
    var vertices: Data
    var indices: Data
    var contagemVertices: Int
    var contagemIndices: Int
    var partesBrutas: [_USDParte]
    var mundo: simd_float4x4
    var materiais: [String]
    var deformacao: _USDDeformacaoExtraida?
    // para o render(_:to:at:)
    var posicoes: [SIMD3<Float>]
    var normais: [SIMD3<Float>]
    var uvs: [SIMD2<Float>]?
    var triangulos: [UInt32]

    @available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
    var partes: [LowLevelMesh.Part] {
        partesBrutas.map {
            LowLevelMesh.Part(indexOffset: $0.indexOffset * 4, indexCount: $0.indexCount, topology: .triangle,
                              materialIndex: $0.materialIndex, bounds: BoundingBox(min: $0.minimo, max: $0.maximo))
        }
    }

    @available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
    var descritor: LowLevelMesh.Descriptor {
        LowLevelMesh.Descriptor(
            vertexCapacity: contagemVertices,
            vertexAttributes: [
                LowLevelMesh.Attribute(semantic: .position, format: .float3, layoutIndex: 0, offset: 0),
                LowLevelMesh.Attribute(semantic: .normal, format: .float3, layoutIndex: 0, offset: 12),
                LowLevelMesh.Attribute(semantic: .uv0, format: .float2, layoutIndex: 0, offset: 24),
            ],
            vertexLayouts: [LowLevelMesh.Layout(bufferIndex: 0, bufferStride: 32)],
            indexCapacity: contagemIndices, indexType: .uInt32)
    }
}

internal struct _USDDeformacaoExtraida {
    var temPele: Bool
    var porVertice: Int
    var juntas: [simd_float4x4]
    var inversas: [simd_float4x4]
    var indicesJuntas: [UInt32]
    var pesos: [Float]
    var geomBind: simd_float4x4
    var temFormas: Bool
    var pesosForma: [Float]
    var deslocamentos: [[SIMD3<Float>]]
    var triangulos: [UInt32]
    var adjacencias: [UInt32]
    var fimAdjacencias: [UInt32]

    @available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
    func dados(id: USDPlayer.DeformationID) -> USDPlayer.DeformationData {
        USDPlayer.DeformationData(
            id: id,
            skinning: temPele ? .init(influencePerVertexCount: UInt8(clamping: porVertice), jointTransforms: juntas,
                                      inverseBindPoses: inversas, influenceJointIndices: indicesJuntas,
                                      influenceWeights: pesos, geometryBindTransform: geomBind) : nil,
            blendShapes: temFormas ? .init(weights: pesosForma, positionOffsets: deslocamentos) : nil,
            renormalization: .init(vertexIndicesPerTriangle: triangulos, vertexAdjacencies: adjacencias,
                                   vertexAdjacencyEndIndices: fimAdjacencias))
    }

    @available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
    func atualizacao(id: USDPlayer.DeformationID, desde a: _USDAssinaturaDeformacao) -> USDPlayer.DeformationData.Update {
        let n = _USDAssinaturaDeformacao(self)
        let pele: USDPlayer.DeformationData.SkinningData.Update? = temPele ? .init(
            jointTransforms: a.juntas == n.juntas ? nil : juntas,
            inverseBindPoses: a.inversas == n.inversas ? nil : inversas,
            influenceJointIndices: a.indices == n.indices ? nil : indicesJuntas,
            influenceWeights: a.pesos == n.pesos ? nil : pesos,
            geometryBindTransform: a.geom == n.geom ? nil : geomBind) : nil
        let formas: USDPlayer.DeformationData.BlendShapeData.Update? = temFormas ? .init(
            weights: a.pesosForma == n.pesosForma ? nil : pesosForma,
            positionOffsets: a.deslocamentos == n.deslocamentos ? nil : deslocamentos) : nil
        let renorm: USDPlayer.DeformationData.RenormalizationData.Update? = a.triangulos == n.triangulos ? nil : .init(
            vertexIndicesPerTriangle: triangulos, vertexAdjacencies: adjacencias,
            vertexAdjacencyEndIndices: fimAdjacencias)
        return USDPlayer.DeformationData.Update(id: id, skinning: pele, blendShapes: formas, renormalization: renorm)
    }
}

/// o UsdPreviewSurface de um material: as entradas com textura (entrada → arquivo) e os valores constantes
internal struct _USDSuperficie {
    var texturas: [String: String] = [:]
    var cor: SIMD3<Float> = SIMD3(0.18, 0.18, 0.18)
    var metalico: Float = 0
    var rugosidade: Float = 0.5
    var opacidade: Float = 1
}

internal struct _USDExtrator {
    let palco: USDStage
    let tempo: USDStage.TimeCode

    static func t(_ s: String) -> USDToken { USDToken(s) }

    func vec3(_ p: USDPrim, _ n: String) -> [SIMD3<Float>]? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let a = p.attribute(named: Self.t(n))
        if let v: USDArray<USDValue.Vec3f> = a.value(at: tempo) { return v.map { $0.simd } }
        if let v: USDArray<USDValue.Vec3d> = a.value(at: tempo) { return v.map { SIMD3<Float>($0.simd) } }
        return nil
    }

    func vec2(_ p: USDPrim, _ n: String) -> [SIMD2<Float>]? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let a = p.attribute(named: Self.t(n))
        if let v: USDArray<USDValue.Vec2f> = a.value(at: tempo) { return v.map { $0.simd } }
        if let v: USDArray<USDValue.Vec2d> = a.value(at: tempo) { return v.map { SIMD2<Float>($0.simd) } }
        return nil
    }

    func inteiros(_ p: USDPrim, _ n: String) -> [Int]? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let a = p.attribute(named: Self.t(n))
        if let v: USDArray<Int32> = a.value(at: tempo) { return v.map { Int($0) } }
        return p[Self.t(n), as: USDArray<Int>.self].map { Array($0) }
    }

    func reais(_ p: USDPrim, _ n: String) -> [Float]? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let a = p.attribute(named: Self.t(n))
        if let v: USDArray<Float> = a.value(at: tempo) { return Array(v) }
        if let v: USDArray<Double> = a.value(at: tempo) { return v.map { Float($0) } }
        return nil
    }

    func real(_ p: USDPrim, _ n: String) -> Float? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let a = p.attribute(named: Self.t(n))
        if let v: Float = a.value(at: tempo) { return v }
        if let v: Double = a.value(at: tempo) { return Float(v) }
        return nil
    }

    func token(_ p: USDPrim, _ n: String) -> String? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let v: USDToken? = p.attribute(named: Self.t(n)).value(at: tempo)
        return v?.string
    }

    func tokens(_ p: USDPrim, _ n: String) -> [String]? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let v: USDArray<USDToken>? = p.attribute(named: Self.t(n)).value(at: tempo)
        return v.map { $0.map(\.string) }
    }

    func matrizes(_ p: USDPrim, _ n: String) -> [simd_float4x4]? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let v: USDArray<USDValue.Matrix4d>? = p.attribute(named: Self.t(n)).value(at: tempo)
        return v.map { $0.map(Self.simd) }
    }

    func matriz(_ p: USDPrim, _ n: String) -> simd_float4x4? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let v: USDValue.Matrix4d? = p.attribute(named: Self.t(n)).value(at: tempo)
        return v.map(Self.simd)
    }

    /// o Gf é por linhas (vetor linha), o simd por colunas: a mesma memória, como o projectiveTransform do USDKit
    static func simd(_ m: USDValue.Matrix4d) -> simd_float4x4 {
        let d = m.projectiveTransform.matrix
        return simd_float4x4(SIMD4<Float>(d.columns.0), SIMD4<Float>(d.columns.1), SIMD4<Float>(d.columns.2),
                             SIMD4<Float>(d.columns.3))
    }

    func alvos(_ p: USDPrim, _ n: String) -> [USDPrim] {
        p.relationship(named: Self.t(n)).targets.map { palco.prim(at: $0.primPath) }.filter(\.isValid)
    }

    /// local→mundo: os xformOp do prim e dos ancestrais (um !resetXformStack! corta a herança)
    func mundo(_ p: USDPrim) -> simd_float4x4 {
        var m = matrix_identity_float4x4
        var atual: USDPrim? = p
        while let x = atual, x.isValid {
            if let l = x.transform(at: tempo) { m = simd_mul(Self.simd(l), m) }
            let ordem = tokens(x, "xformOpOrder") ?? []
            if ordem.contains("!resetXformStack!") { break }
            atual = x.parent
        }
        return m
    }

    func visivel(_ p: USDPrim) -> Bool {
        var atual: USDPrim? = p
        while let x = atual, x.isValid {
            if token(x, "visibility") == "invisible" { return false }
            if let pr = token(x, "purpose"), pr == "guide" || pr == "proxy" { return false }
            atual = x.parent
        }
        return true
    }

    func materialLigado(_ p: USDPrim) -> String {
        var atual: USDPrim? = p
        while let x = atual, x.isValid {
            if let m = alvos(x, "material:binding").first { return m.path.description }
            atual = x.parent
        }
        return ""
    }

    func malhas(_ erros: inout [USDRenderError]) -> [_USDMalhaExtraida] {
        var r: [_USDMalhaExtraida] = []
        for p in palco.pseudoRoot.descendants where p.isSchema(Self.t("Mesh")) && visivel(p) {
            if let m = malha(p, &erros) { r.append(m) }
        }
        return r
    }

    func malha(_ p: USDPrim, _ erros: inout [USDRenderError]) -> _USDMalhaExtraida? {
        let caminho = p.path.description
        guard let pontos = vec3(p, "points"), !pontos.isEmpty,
              let contagens = inteiros(p, "faceVertexCounts"), let cantos = inteiros(p, "faceVertexIndices") else {
            erros.append(USDRenderError("\(caminho): Mesh sem points, faceVertexCounts ou faceVertexIndices"))
            return nil
        }
        guard contagens.reduce(0, +) == cantos.count, cantos.allSatisfy({ $0 >= 0 && $0 < pontos.count }) else {
            erros.append(USDRenderError("\(caminho): faceVertexCounts/faceVertexIndices inconsistentes com points"))
            return nil
        }
        let esquerda = token(p, "orientation") == "leftHanded"
        let normaisFonte = vec3(p, "normals") ?? vec3(p, "primvars:normals")
        let indicesNormais = inteiros(p, "primvars:normals:indices")
        var uvFonte: [SIMD2<Float>]? = nil, indicesUV: [Int]? = nil
        for nome in ["primvars:st", "primvars:st0", "primvars:UVMap", "primvars:uv"] {
            if let v = vec2(p, nome) { uvFonte = v; indicesUV = inteiros(p, nome + ":indices"); break }
        }

        // um vértice por canto
        let nc = cantos.count
        var posicoes = cantos.map { pontos[$0] }
        var normais = [SIMD3<Float>](repeating: .zero, count: nc)
        var uvs: [SIMD2<Float>]? = uvFonte == nil ? nil : [SIMD2<Float>](repeating: .zero, count: nc)
        var faceDoCanto = [Int](repeating: 0, count: nc)
        do {
            var k = 0
            for (f, n) in contagens.enumerated() { for _ in 0..<n { faceDoCanto[k] = f; k += 1 } }
        }
        func primvar<T>(_ fonte: [T], _ idx: [Int]?, canto k: Int) -> T? {
            let n = idx?.count ?? fonte.count
            let pos: Int
            if n == nc { pos = k }
            else if n == pontos.count { pos = cantos[k] }
            else if n == contagens.count { pos = faceDoCanto[k] }
            else if n == 1 { pos = 0 }
            else { return nil }
            let i = idx.map { $0[pos] } ?? pos
            return i >= 0 && i < fonte.count ? fonte[i] : nil
        }
        var temNormais = normaisFonte != nil
        for k in 0..<nc {
            if let nf = normaisFonte {
                if let v = primvar(nf, indicesNormais, canto: k) { normais[k] = v } else { temNormais = false }
            }
            if let uf = uvFonte, let v = primvar(uf, indicesUV, canto: k) { uvs![k] = v }
        }

        // triângulos por face, em leque
        var trisDaFace: [[UInt32]] = []
        trisDaFace.reserveCapacity(contagens.count)
        var base = 0
        for n in contagens {
            var t: [UInt32] = []
            if n >= 3 {
                for i in 1..<(n - 1) {
                    let a = UInt32(base), b = UInt32(base + i), c = UInt32(base + i + 1)
                    t += esquerda ? [a, c, b] : [a, b, c]
                }
            }
            trisDaFace.append(t)
            base += n
        }
        if !temNormais {
            if normaisFonte != nil {
                erros.append(USDRenderError("\(caminho): normals com contagem inválida; usadas as normais das faces"))
            }
            for t in trisDaFace where t.count >= 3 {
                var soma = SIMD3<Float>.zero
                var i = 0
                while i + 2 < t.count {
                    soma += simd_cross(posicoes[Int(t[i + 1])] - posicoes[Int(t[i])], posicoes[Int(t[i + 2])] - posicoes[Int(t[i])])
                    i += 3
                }
                let nrm = simd_length(soma) > 0 ? simd_normalize(soma) : SIMD3<Float>(0, 1, 0)
                for v in Set(t) { normais[Int(v)] = nrm }
            }
        }

        // partes: os GeomSubset de materialBind, depois o resto
        var grupos: [(faces: [Int], material: String)] = []
        var usadas = Set<Int>()
        for filho in p.children where filho.isSchema(Self.t("GeomSubset")) {
            guard (token(filho, "familyName") ?? "") == "materialBind", let faces = inteiros(filho, "indices") else { continue }
            let validas = faces.filter { $0 >= 0 && $0 < contagens.count && !usadas.contains($0) }
            usadas.formUnion(validas)
            grupos.append((validas, alvos(filho, "material:binding").first?.path.description ?? materialLigado(p)))
        }
        let resto = (0..<contagens.count).filter { !usadas.contains($0) }
        if !resto.isEmpty || grupos.isEmpty { grupos.append((resto, materialLigado(p))) }

        var materiais: [String] = []
        var indices: [UInt32] = []
        var partes: [_USDParte] = []
        for g in grupos {
            let inicio = indices.count
            for f in g.faces { indices += trisDaFace[f] }
            guard indices.count > inicio else { continue }
            var mi = materiais.firstIndex(of: g.material) ?? -1
            if mi < 0 { materiais.append(g.material); mi = materiais.count - 1 }
            var lo = SIMD3<Float>(repeating: .infinity), hi = SIMD3<Float>(repeating: -.infinity)
            for i in indices[inicio...] { lo = simd_min(lo, posicoes[Int(i)]); hi = simd_max(hi, posicoes[Int(i)]) }
            partes.append(_USDParte(indexOffset: inicio, indexCount: indices.count - inicio, materialIndex: mi,
                                    minimo: lo, maximo: hi))
        }

        let deformacao = self.deformacao(p, cantos: cantos, pontos: pontos.count, triangulos: indices, &erros)
        // os deslocamentos das formas entram nas posições de repouso só quando a deformação não é entregue à parte
        if deformacao == nil { _ = posicoes }

        var vertices = Data(count: nc * 32)
        vertices.withUnsafeMutableBytes { (b: UnsafeMutableRawBufferPointer) in
            for k in 0..<nc {
                let o = k * 32
                b.storeBytes(of: posicoes[k].x, toByteOffset: o, as: Float.self)
                b.storeBytes(of: posicoes[k].y, toByteOffset: o + 4, as: Float.self)
                b.storeBytes(of: posicoes[k].z, toByteOffset: o + 8, as: Float.self)
                b.storeBytes(of: normais[k].x, toByteOffset: o + 12, as: Float.self)
                b.storeBytes(of: normais[k].y, toByteOffset: o + 16, as: Float.self)
                b.storeBytes(of: normais[k].z, toByteOffset: o + 20, as: Float.self)
                let uv = uvs?[k] ?? .zero
                b.storeBytes(of: uv.x, toByteOffset: o + 24, as: Float.self)
                b.storeBytes(of: uv.y, toByteOffset: o + 28, as: Float.self)
            }
        }
        let dadosIndices = indices.withUnsafeBufferPointer { Data(buffer: $0) }
        posicoes.reserveCapacity(0)
        return _USDMalhaExtraida(caminho: caminho, vertices: vertices, indices: dadosIndices, contagemVertices: nc,
                                 contagemIndices: indices.count, partesBrutas: partes, mundo: mundo(p),
                                 materiais: materiais, deformacao: deformacao, posicoes: posicoes, normais: normais,
                                 uvs: uvs, triangulos: indices)
    }

    // MARK: UsdSkel

    func animacao(_ malha: USDPrim, _ esqueleto: USDPrim?) -> USDPrim? {
        if let a = alvos(malha, "skel:animationSource").first { return a }
        if let e = esqueleto, let a = alvos(e, "skel:animationSource").first { return a }
        var atual = malha.parent
        while let x = atual, x.isValid {
            if let a = alvos(x, "skel:animationSource").first { return a }
            atual = x.parent
        }
        return nil
    }

    func deformacao(_ p: USDPrim, cantos: [Int], pontos: Int, triangulos: [UInt32],
                    _ erros: inout [USDRenderError]) -> _USDDeformacaoExtraida? {
        let esqueleto = alvos(p, "skel:skeleton").first
        let nomesFormas = tokens(p, "skel:blendShapes") ?? []
        let alvosFormas = alvos(p, "skel:blendShapeTargets")
        let temFormas = !nomesFormas.isEmpty && !alvosFormas.isEmpty
        guard esqueleto != nil || temFormas else { return nil }
        let anim = animacao(p, esqueleto)
        let nc = cantos.count

        var d = _USDDeformacaoExtraida(temPele: false, porVertice: 0, juntas: [], inversas: [], indicesJuntas: [],
                                       pesos: [], geomBind: matrix_identity_float4x4, temFormas: false,
                                       pesosForma: [], deslocamentos: [], triangulos: triangulos, adjacencias: [],
                                       fimAdjacencias: [])
        if let e = esqueleto {
            let juntas = tokens(e, "joints") ?? []
            let repouso = matrizes(e, "restTransforms") ?? []
            let bind = matrizes(e, "bindTransforms") ?? []
            let ji = inteiros(p, "primvars:skel:jointIndices") ?? []
            let jw = reais(p, "primvars:skel:jointWeights") ?? []
            if juntas.isEmpty || ji.isEmpty || ji.count != jw.count {
                erros.append(USDRenderError("\(p.path.description): UsdSkel sem joints ou com jointIndices/jointWeights inconsistentes"))
            } else {
                // locais: a animação no instante, senão o repouso
                var locais = (0..<juntas.count).map { $0 < repouso.count ? repouso[$0] : matrix_identity_float4x4 }
                if let a = anim {
                    let nomesAnim = tokens(a, "joints") ?? []
                    let tr = vec3(a, "translations") ?? []
                    let rot: [USDValue.Quatf] = {
                        guard a.hasAttribute(named: Self.t("rotations")) else { return [] }
                        let v: USDArray<USDValue.Quatf>? = a.attribute(named: Self.t("rotations")).value(at: tempo)
                        return v.map { Array($0) } ?? []
                    }()
                    for (i, nome) in nomesAnim.enumerated() {
                        guard let j = juntas.firstIndex(of: nome) else { continue }
                        var m = matrix_identity_float4x4
                        if i < rot.count {
                            let q = rot[i]
                            m = simd_float4x4(simd_quatf(ix: q.imaginary.x, iy: q.imaginary.y, iz: q.imaginary.z, r: q.real))
                        }
                        if i < tr.count { m.columns.3 = SIMD4<Float>(tr[i], 1) }
                        locais[j] = m
                    }
                }
                // espaço do esqueleto: compõe pelo caminho do pai ("a/b" é filho de "a")
                var espaco = [simd_float4x4](repeating: matrix_identity_float4x4, count: juntas.count)
                for (j, nome) in juntas.enumerated() {
                    var m = locais[j]
                    if let corte = nome.lastIndex(of: "/"), let pai = juntas.firstIndex(of: String(nome[..<corte])), pai < j {
                        m = simd_mul(espaco[pai], m)
                    }
                    espaco[j] = m
                }
                let porPonto = ji.count / Swift.max(1, pontos)
                let constante = ji.count < pontos
                let k = constante ? ji.count : porPonto
                var idx: [UInt32] = [], pes: [Float] = []
                idx.reserveCapacity(nc * k)
                pes.reserveCapacity(nc * k)
                for c in cantos {
                    let o = constante ? 0 : c * k
                    for i in 0..<k {
                        idx.append(UInt32(clamping: Swift.max(0, ji[o + i])))
                        pes.append(jw[o + i])
                    }
                }
                d.temPele = true
                d.porVertice = k
                d.juntas = espaco
                d.inversas = bind.map { $0.inverse }
                d.indicesJuntas = idx
                d.pesos = pes
                d.geomBind = matriz(p, "primvars:skel:geomBindTransform") ?? matrix_identity_float4x4
            }
        }
        if temFormas {
            var pesosAnim: [String: Float] = [:]
            if let a = anim, let nomes = tokens(a, "blendShapes"), let w = reais(a, "blendShapeWeights") {
                for (i, n) in nomes.enumerated() where i < w.count { pesosAnim[n] = w[i] }
            }
            d.temFormas = true
            d.pesosForma = nomesFormas.map { pesosAnim[$0] ?? 0 }
            d.deslocamentos = alvosFormas.map { forma in
                let off = vec3(forma, "offsets") ?? []
                var porPonto = [SIMD3<Float>](repeating: .zero, count: pontos)
                if let pi = inteiros(forma, "pointIndices") {
                    for (i, q) in pi.enumerated() where i < off.count && q >= 0 && q < pontos { porPonto[q] = off[i] }
                } else {
                    for i in 0..<Swift.min(off.count, pontos) { porPonto[i] = off[i] }
                }
                return cantos.map { porPonto[$0] }
            }
        }
        // renormalização: para cada vértice, os triângulos que tocam o mesmo ponto
        var trisDoPonto = [[UInt32]](repeating: [], count: pontos)
        for t in 0..<(triangulos.count / 3) {
            for i in 0..<3 { trisDoPonto[cantos[Int(triangulos[t * 3 + i])]].append(UInt32(t)) }
        }
        var adj: [UInt32] = [], fim: [UInt32] = []
        fim.reserveCapacity(nc)
        for c in cantos {
            adj += trisDoPonto[c]
            fim.append(UInt32(adj.count))
        }
        d.adjacencias = adj
        d.fimAdjacencias = fim
        return d
    }

    // MARK: materiais

    func superficie(_ caminho: String, _ erros: inout [USDRenderError]) -> _USDSuperficie {
        var s = _USDSuperficie()
        let material = palco.prim(at: USDLayer.Path(caminho))
        guard material.isValid else {
            erros.append(USDRenderError("\(caminho): material:binding aponta para um prim que não existe"))
            return s
        }
        var shader: USDPrim? = nil
        for nome in ["outputs:surface", "outputs:realitykit:surface", "outputs:mtlx:surface"] {
            if material.hasAttribute(named: Self.t(nome)),
               let c = material.attribute(named: Self.t(nome)).connections.first {
                shader = palco.prim(at: c.primPath)
                break
            }
        }
        guard let sh = shader, sh.isValid else { return s }
        if let c = vec3(sh, "inputs:diffuseColor")?.first ?? valor3(sh, "inputs:diffuseColor") { s.cor = c }
        if let v = real(sh, "inputs:metallic") { s.metalico = v }
        if let v = real(sh, "inputs:roughness") { s.rugosidade = v }
        if let v = real(sh, "inputs:opacity") { s.opacidade = v }
        for a in sh.attributes where a.name.string.hasPrefix("inputs:") {
            guard let c = a.connections.first else { continue }
            let tex = palco.prim(at: c.primPath)
            guard tex.isValid, token(tex, "info:id") == "UsdUVTexture",
                  tex.hasAttribute(named: Self.t("inputs:file")) else { continue }
            let ativo: USDLayer.AssetPath? = tex.attribute(named: Self.t("inputs:file")).value(at: tempo)
            guard let ap = ativo, !ap.authoredPath.isEmpty else { continue }
            let entrada = String(a.name.string.dropFirst("inputs:".count))
            s.texturas[entrada] = resolver(ap)
        }
        return s
    }

    func valor3(_ p: USDPrim, _ n: String) -> SIMD3<Float>? {
        guard p.hasAttribute(named: Self.t(n)) else { return nil }
        let a = p.attribute(named: Self.t(n))
        if let v: USDValue.Vec3f = a.value(at: tempo) { return v.simd }
        if let v: USDValue.Vec3d = a.value(at: tempo) { return SIMD3<Float>(v.simd) }
        return nil
    }

    /// caminho resolvido pelo leitor, senão relativo ao arquivo da camada raiz
    func resolver(_ ap: USDLayer.AssetPath) -> String {
        if let r = ap.resolvedPath, !r.isEmpty { return r }
        let a = ap.authoredPath
        if a.hasPrefix("/") { return a }
        guard let raiz = palco.rootLayer.resolvedPath?.string else { return a }
        let dir = (raiz as NSString).deletingLastPathComponent
        let rel = a.hasPrefix("./") ? String(a.dropFirst(2)) : a
        return (dir as NSString).appendingPathComponent(rel)
    }
}

// MARK: - imagens

internal enum _USDImagem {
    static func decodificar(_ dados: Data) -> CGImage? {
        guard let fonte = CGImageSourceCreateWithData(dados as CFData, nil) else { return nil }
        return CGImageSourceCreateImageAtIndex(fonte, 0, nil)
    }

    static func carregar(arquivo: String) -> Result<CGImage, USDRenderError> {
        guard let dados = FileManager.default.contents(atPath: arquivo) else {
            return .failure(USDRenderError("textura não encontrada: \(arquivo)"))
        }
        guard let img = decodificar(dados) else {
            return .failure(USDRenderError("textura que o ImageIO não decodifica: \(arquivo)"))
        }
        return .success(img)
    }

    /// RGBA8 sRGB, linhas de cima para baixo, um nível de mipmap
    @available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
    static func dados(id: USDPlayer.TextureID, caminho: String, imagem: CGImage) -> USDPlayer.TextureData {
        let w = imagem.width, h = imagem.height
        var bytes = Data(count: w * h * 4)
        bytes.withUnsafeMutableBytes { (b: UnsafeMutableRawBufferPointer) in
            guard let ctx = CGContext(data: b.baseAddress, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4,
                                      space: CGColorSpaceCreateDeviceRGB(),
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { return }
            ctx.draw(imagem, in: CGRect(x: 0, y: 0, width: w, height: h))
        }
        let descritor = LowLevelTexture.Descriptor(textureType: .type2D, pixelFormat: .rgba8Unorm_srgb, width: w,
                                                   height: h, depth: 1, mipmapLevelCount: 1, arrayLength: 1,
                                                   textureUsage: .shaderRead)
        return USDPlayer.TextureData(id: id, assetPath: caminho, descriptor: descritor,
                                     layout: [USDPlayer.TextureLevelInfo(dataOffset: 0, byteCountPerRow: w * 4,
                                                                         byteCountPerImage: w * h * 4)],
                                     data: bytes)
    }
}
