// mOS — _USDKit_RealityKit, onda 14: o USDStageComponent (macOS 27). Assinaturas do .swiftinterface do SDK; o código
// é do mOS. O render(_:to:at:) passa o palco pelo USDPlayer e monta, como filhos da entidade, um ModelEntity por malha
// e por instância (MeshResource com posições, normais, uv e triângulos; PhysicallyBasedMaterial com a cor, o metálico,
// a rugosidade e a textura de diffuseColor do UsdPreviewSurface); um novo render troca os filhos do anterior. O
// componente fica na entidade com rendersAutomatically falso. Um componente criado com init(_:timeCode:) tem
// rendersAutomatically verdadeiro: sem o laço de sistemas do RealityKit do macOS, o mOS o desenha quando alguém espera
// por ele (waitForRenderCompletion) e o timeCode mudou desde o último desenho. O stage não entra no Codable (o macOS
// também não o serializa): decodificado, o componente vem sem palco.
public import Foundation
public import RealityKit
@_spi(RealityKit) public import RealityFoundation
public import Spatial
@_exported public import USDKit
public import simd
import CoreGraphics

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
public struct USDStageComponent: RealityFoundation.Component {
    public struct RenderResult: Sendable {
        public enum Status: Sendable {
            case completed
            case failed

            public static func == (a: USDStageComponent.RenderResult.Status, b: USDStageComponent.RenderResult.Status) -> Bool {
                switch (a, b) {
                case (.completed, .completed), (.failed, .failed): return true
                default: return false
                }
            }
            public func hash(into hasher: inout Hasher) {
                switch self {
                case .completed: hasher.combine(0)
                case .failed: hasher.combine(1)
                }
            }
            public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
        }
        public let status: USDStageComponent.RenderResult.Status
        public let errors: [USDRenderError]

        internal init(status: USDStageComponent.RenderResult.Status, errors: [USDRenderError]) {
            self.status = status
            self.errors = errors
        }
    }

    public let allowsHitTesting: Bool
    public let rendersAutomatically: Bool
    internal let _palco: USDStage?
    internal var _tempo: USDStage.TimeCode

    public var stage: USDStage? { _palco }

    public var timeCode: USDStage.TimeCode {
        get { _tempo }
        set { _tempo = newValue }
    }

    internal init(_palco: USDStage?, tempo: USDStage.TimeCode, colisao: Bool, automatico: Bool) {
        self._palco = _palco
        self._tempo = tempo
        self.allowsHitTesting = colisao
        self.rendersAutomatically = automatico
    }

    /// sem palco: um marcador para o render(_:to:at:) e para a colisão
    @MainActor public init(allowsHitTesting: Bool = true) {
        self.init(_palco: nil, tempo: .default, colisao: allowsHitTesting, automatico: false)
    }

    @MainActor public init(_ stage: USDStage, timeCode: USDStage.TimeCode = .default, allowsHitTesting: Bool = true) async {
        self.init(_palco: stage, tempo: timeCode, colisao: allowsHitTesting, automatico: true)
    }

    nonisolated(nonsending) public static func render(_ stage: USDStage, to entity: RealityFoundation.Entity,
                                                     at timeCode: USDStage.TimeCode = .default) async -> USDStageComponent.RenderResult {
        await MainActor.run {
            _USDRenderizador.renderizar(stage, em: entity, tempo: timeCode,
                                        componente: USDStageComponent(_palco: stage, tempo: timeCode, colisao: true,
                                                                      automatico: false))
        }
    }

    @MainActor public static func waitForRenderCompletion(on entity: RealityFoundation.Entity) async -> USDStageComponent.RenderResult {
        guard let c = entity.components[USDStageComponent.self] else {
            return RenderResult(status: .failed, errors: [USDRenderError("a entidade não tem USDStageComponent")])
        }
        if let ultimo = _USDRenderizador.ultimo(entity), ultimo.tempo == c.timeCode { return ultimo.resultado }
        guard let palco = c.stage else {
            return RenderResult(status: .failed, errors: [USDRenderError("o USDStageComponent não tem palco")])
        }
        return _USDRenderizador.renderizar(palco, em: entity, tempo: c.timeCode, componente: c)
    }
}

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDStageComponent: Equatable {
    nonisolated public static func == (lhs: USDStageComponent, rhs: USDStageComponent) -> Bool {
        lhs._palco == rhs._palco && lhs._tempo == rhs._tempo && lhs.allowsHitTesting == rhs.allowsHitTesting
            && lhs.rendersAutomatically == rhs.rendersAutomatically
    }
}

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDStageComponent: Codable {
    private enum _Chave: String, CodingKey {
        case allowsHitTesting, rendersAutomatically, timeCode, isPreTime
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chave.self)
        let colisao = try c.decodeIfPresent(Bool.self, forKey: .allowsHitTesting) ?? true
        let automatico = try c.decodeIfPresent(Bool.self, forKey: .rendersAutomatically) ?? false
        let pre = try c.decodeIfPresent(Bool.self, forKey: .isPreTime) ?? false
        let tempo: USDStage.TimeCode
        if let v = try c.decodeIfPresent(Double.self, forKey: .timeCode) {
            tempo = pre ? USDStage.TimeCode(preTime: v) : USDStage.TimeCode(v)
        } else {
            tempo = .default
        }
        self.init(_palco: nil, tempo: tempo, colisao: colisao, automatico: automatico)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chave.self)
        try c.encode(allowsHitTesting, forKey: .allowsHitTesting)
        try c.encode(rendersAutomatically, forKey: .rendersAutomatically)
        try c.encodeIfPresent(_tempo.value, forKey: .timeCode)
        if _tempo.isPreTime { try c.encode(true, forKey: .isPreTime) }
    }
}

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDStageComponent.RenderResult.Status: Equatable {}

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
extension USDStageComponent.RenderResult.Status: Hashable {}

// MARK: - espaço de coordenadas de um prim (visionOS)

@available(macOS, unavailable)
@available(iOS, unavailable)
@available(tvOS, unavailable)
@available(visionOS 27.0, *)
extension USDStageComponent {
    /// o espaço do prim em `path`: a matriz mundo da entidade raiz vezes o local→mundo do prim no palco do componente
    @MainActor public static func coordinateSpace(on root: RealityFoundation.Entity, at path: USDLayer.Path,
                                                  timeCode: USDStage.TimeCode? = nil) -> some Spatial.CoordinateSpace3DFloat {
        var m = root.transformMatrix(relativeTo: nil)
        if let c = root.components[USDStageComponent.self], let palco = c.stage {
            let prim = palco.prim(at: path)
            if prim.isValid {
                m = simd_mul(m, _USDExtrator(palco: palco, tempo: timeCode ?? c.timeCode).mundo(prim))
            }
        }
        return _USDEspacoDoPrim(matriz: m)
    }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
internal struct _USDEspacoDoPrim: CoordinateSpace3DFloat {
    let matriz: simd_float4x4
    var ancestorSpace: WorldReferenceCoordinateSpace? { .worldReference }
    func ancestorFromSpaceTransformFloat() throws -> ProjectiveTransform3DFloat {
        ProjectiveTransform3DFloat(matrix: matriz)
    }
}

// MARK: - montagem das entidades

@available(macOS 27.0, macCatalyst 27.0, iOS 27.0, visionOS 27.0, tvOS 27.0, *)
@MainActor internal enum _USDRenderizador {
    final class Estado {
        weak var raiz: Entity?
        var filhos: [Entity] = []
        var tempo: USDStage.TimeCode = .default
        var resultado = USDStageComponent.RenderResult(status: .completed, errors: [])
        init(_ raiz: Entity) { self.raiz = raiz }
    }

    static var estados: [ObjectIdentifier: Estado] = [:]

    static func estado(_ e: Entity) -> Estado {
        estados = estados.filter { $0.value.raiz != nil }
        if let s = estados[ObjectIdentifier(e)], s.raiz === e { return s }
        let s = Estado(e)
        estados[ObjectIdentifier(e)] = s
        return s
    }

    static func ultimo(_ e: Entity) -> Estado? {
        guard let s = estados[ObjectIdentifier(e)], s.raiz === e, !s.filhos.isEmpty || !s.resultado.errors.isEmpty else { return nil }
        return s
    }

    static func renderizar(_ palco: USDStage, em raiz: Entity, tempo: USDStage.TimeCode,
                           componente: USDStageComponent) -> USDStageComponent.RenderResult {
        var erros: [USDRenderError] = []
        let x = _USDExtrator(palco: palco, tempo: tempo)
        let malhas = x.malhas(&erros)
        var materiais: [String: any RealityFoundation.Material] = [:]
        var imagens: [String: TextureResource] = [:]
        for m in malhas {
            for c in m.materiais where materiais[c] == nil {
                let s = c.isEmpty ? _USDSuperficie() : x.superficie(c, &erros)
                var pbr = PhysicallyBasedMaterial()
                var textura: PhysicallyBasedMaterial.Texture? = nil
                if let arquivo = s.texturas["diffuseColor"] {
                    if let t = imagens[arquivo] {
                        textura = PhysicallyBasedMaterial.Texture(t)
                    } else {
                        switch _USDImagem.carregar(arquivo: arquivo) {
                        case .success(let img):
                            if let t = try? TextureResource.generate(from: img, withName: nil,
                                                                     options: .init(semantic: .color)) {
                                imagens[arquivo] = t
                                textura = PhysicallyBasedMaterial.Texture(t)
                            }
                        case .failure(let e):
                            erros.append(e)
                        }
                    }
                }
                let cor = CGColor(srgbRed: CGFloat(s.cor.x), green: CGFloat(s.cor.y), blue: CGFloat(s.cor.z),
                                  alpha: CGFloat(s.opacidade))
                pbr.baseColor = PhysicallyBasedMaterial.BaseColor(__tint: textura == nil ? cor : CGColor(srgbRed: 1, green: 1, blue: 1, alpha: CGFloat(s.opacidade)),
                                                                  texture: textura)
                pbr.metallic = PhysicallyBasedMaterial.Metallic(scale: s.metalico)
                pbr.roughness = PhysicallyBasedMaterial.Roughness(scale: s.rugosidade)
                materiais[c] = pbr
            }
        }

        let est = estado(raiz)
        for f in est.filhos { f.removeFromParent() }
        est.filhos = []
        for m in malhas {
            var d = MeshDescriptor(name: m.caminho)
            d.positions = MeshBuffers.Positions(m.posicoes)
            d.normals = MeshBuffers.Normals(m.normais)
            if let uv = m.uvs { d.textureCoordinates = MeshBuffers.TextureCoordinates(uv) }
            d.primitives = .triangles(m.triangulos)
            var porTri: [UInt32] = []
            for p in m.partesBrutas {
                porTri += [UInt32](repeating: UInt32(p.materialIndex), count: p.indexCount / 3)
            }
            d.materials = m.materiais.count > 1 ? .perFace(porTri) : .allFaces(0)
            let recurso: MeshResource
            do {
                recurso = try MeshResource.generate(from: [d])
            } catch {
                erros.append(USDRenderError("\(m.caminho): \(error.localizedDescription)"))
                continue
            }
            let mats = m.materiais.map { materiais[$0] ?? PhysicallyBasedMaterial() }
            let filho = ModelEntity(mesh: recurso, materials: mats)
            filho.name = m.caminho
            filho.transform = Transform(matrix: m.mundo)
            raiz.addChild(filho)
            est.filhos.append(filho)
        }
        // falha quando havia malhas e nenhuma virou entidade; erros parciais (uma textura, um prim) vêm junto com completed
        let falhou = !erros.isEmpty && est.filhos.isEmpty
        let resultado = USDStageComponent.RenderResult(status: falhou ? .failed : .completed, errors: erros)
        est.tempo = tempo
        est.resultado = resultado
        var c = componente
        c.timeCode = tempo
        raiz.components.set(c)
        return resultado
    }
}
