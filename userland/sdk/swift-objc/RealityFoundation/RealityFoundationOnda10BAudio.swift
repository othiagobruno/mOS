// mOS — RealityFoundation, onda 10 (grupo B): grupos de mixagem de áudio (macOS 15) e reverberação simulada por malha
// (macOS 27). AudioMixGroup (ganho com rampa no tempo, velocidade e mudo) e AudioMixGroupsComponent; o controlador de
// reprodução procura o grupo citado em mixGroupName na entidade e nos ancestrais e soma o ganho dele (veja
// _rkGanhoTotal no RealityFoundationOnda7Audio.swift). ReverbMeshResource guarda a malha acústica (triângulos com o
// índice de material de cada um) e Reverb.simulated(mesh:materials:) a reverberação que a usa. Assinaturas do
// .swiftinterface do SDK.
import Foundation
import simd

// MARK: - AudioMixGroup

@available(macOS 15.0, *)
public struct AudioMixGroup {
    public let name: String
    public var speed: Double
    public var isMuted: Bool

    internal var _rkGanhoInicial: Audio.Decibel = 0
    internal var _rkGanhoFinal: Audio.Decibel = 0
    internal var _rkInicioRampa: TimeInterval = 0
    internal var _rkDuracaoRampa: TimeInterval = 0

    public init(name: String) {
        self.name = name
        speed = 1
        isMuted = false
    }

    /// o ganho no instante atual: durante uma rampa de fade, interpolado em dB
    public var gain: Audio.Decibel {
        get {
            guard _rkDuracaoRampa > 0 else { return _rkGanhoFinal }
            let t = (ProcessInfo.processInfo.systemUptime - _rkInicioRampa) / _rkDuracaoRampa
            if t >= 1 { return _rkGanhoFinal }
            let a = _rkGanhoInicial.isFinite ? _rkGanhoInicial : -96
            let b = _rkGanhoFinal.isFinite ? _rkGanhoFinal : -96
            return a + (b - a) * Swift.max(0, t)
        }
        set {
            _rkGanhoInicial = newValue
            _rkGanhoFinal = newValue
            _rkDuracaoRampa = 0
        }
    }

    public mutating func fade(to gain: Audio.Decibel, duration: TimeInterval) {
        let atual = self.gain
        _rkGanhoInicial = atual
        _rkGanhoFinal = gain
        _rkInicioRampa = ProcessInfo.processInfo.systemUptime
        _rkDuracaoRampa = Swift.max(0, duration)
    }
}

@available(macOS 15.0, *)
extension AudioMixGroup: Equatable {
    public static func == (lhs: AudioMixGroup, rhs: AudioMixGroup) -> Bool {
        lhs.name == rhs.name && lhs._rkGanhoFinal == rhs._rkGanhoFinal && lhs.speed == rhs.speed && lhs.isMuted == rhs.isMuted
    }
}

@available(macOS 15.0, *)
extension AudioMixGroup: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(name)
        hasher.combine(_rkGanhoFinal)
        hasher.combine(speed)
        hasher.combine(isMuted)
    }
}

// MARK: - AudioMixGroupsComponent

@available(macOS 15.0, *)
public struct AudioMixGroupsComponent {
    internal var _rkGrupos: [AudioMixGroup]

    public init(mixGroups: [AudioMixGroup] = []) {
        _rkGrupos = []
        for g in mixGroups { set(g) }
    }

    /// um grupo por nome: gravar de novo substitui o anterior
    public mutating func set(_ mixGroup: AudioMixGroup) {
        if let i = _rkGrupos.firstIndex(where: { $0.name == mixGroup.name }) { _rkGrupos[i] = mixGroup }
        else { _rkGrupos.append(mixGroup) }
    }

    public mutating func remove(named name: String) {
        _rkGrupos.removeAll { $0.name == name }
    }

    public func mixGroup(named name: String) -> AudioMixGroup? {
        _rkGrupos.first { $0.name == name }
    }
}

@available(macOS 15.0, *)
extension AudioMixGroupsComponent: Hashable {
    public static func == (a: AudioMixGroupsComponent, b: AudioMixGroupsComponent) -> Bool { a._rkGrupos == b._rkGrupos }

    public func hash(into hasher: inout Hasher) { hasher.combine(_rkGrupos) }
}

@available(macOS 15.0, *)
extension AudioMixGroupsComponent: Component {
    public static func __fromCore(_ coreComponent: __ComponentRef) -> AudioMixGroupsComponent { _rkLerComponente(coreComponent, AudioMixGroupsComponent.self) }
    public func __toCore(_ coreComponent: __ComponentRef) { _rkGravarComponente(self, coreComponent) }
    public static var __coreComponentType: __ComponentTypeRef { __ComponentTypeRef(_nucleo: AudioMixGroupsComponent.self) }
}

/// o grupo de mixagem de uma reprodução: o nome vem da configuração do recurso e o grupo, da entidade ou de um ancestral
@MainActor
internal func _rkGrupoMixagem(_ c: AudioPlaybackController) -> AudioMixGroup? {
    guard let nome = (c.resource as? AudioFileResource)?.configuration.mixGroupName else { return nil }
    var e = c.entity
    while let atual = e {
        if let g = atual._rkLer(AudioMixGroupsComponent.self)?.mixGroup(named: nome) { return g }
        e = atual.parent
    }
    return nil
}

/// o ganho em dB que o grupo soma (mudo é silêncio)
@MainActor
internal func _rkGanhoGrupoMixagem(_ c: AudioPlaybackController) -> Audio.Decibel {
    guard let g = _rkGrupoMixagem(c) else { return 0 }
    return g.isMuted ? -.infinity : g.gain
}

// MARK: - ReverbMeshResource

final public class ReverbMeshResource: Resource {
    internal let _rkPosicoes: [SIMD3<Float>]
    internal let _rkIndices: [UInt32]
    internal let _rkMateriais: [UInt32]
    internal let _rkID: UInt64

    /// confere a malha: índices em trios, dentro dos vértices, e um índice de material por triângulo (ou nenhum: todos 0)
    internal static func _rkValidar(_ posicoes: [SIMD3<Float>], _ indices: [UInt32], _ materiais: [UInt32]) throws -> [UInt32] {
        guard indices.count % 3 == 0 else { throw _RKErro("ReverbMeshResource: triangleIndices precisa de múltiplo de 3 índices") }
        for i in indices where Int(i) >= posicoes.count {
            throw _RKErro("ReverbMeshResource: índice \(i) fora dos \(posicoes.count) vértices")
        }
        let n = indices.count / 3
        guard materiais.isEmpty || materiais.count == n else {
            throw _RKErro("ReverbMeshResource: \(materiais.count) materiais para \(n) triângulos")
        }
        return materiais.isEmpty ? Array(repeating: 0, count: n) : materiais
    }

    public init(positions: [SIMD3<Float>], triangleIndices: [UInt32], materials: [UInt32]) throws {
        _rkMateriais = try ReverbMeshResource._rkValidar(positions, triangleIndices, materials)
        _rkPosicoes = positions
        _rkIndices = triangleIndices
        _rkID = _rkNovoID()
    }

    public init(from descriptors: [MeshDescriptor]) throws {
        var pts: [SIMD3<Float>] = []
        var tris: [UInt32] = []
        var mats: [UInt32] = []
        for (k, d) in descriptors.enumerated() {
            for p in try _rkPartesDeDescritor(d, indice: k) {
                let base = UInt32(pts.count)
                pts.append(contentsOf: p.positions.elements)
                guard let idx = p.triangleIndices else { continue }
                for i in idx { tris.append(base + i) }
                mats.append(contentsOf: Array(repeating: UInt32(Swift.max(0, p.materialIndex)), count: idx.count / 3))
            }
        }
        guard !tris.isEmpty else { throw _RKErro("ReverbMeshResource: os descritores não têm triângulos") }
        _rkMateriais = try ReverbMeshResource._rkValidar(pts, tris, mats)
        _rkPosicoes = pts
        _rkIndices = tris
        _rkID = _rkNovoID()
    }

    final public var __coreAsset: __AssetRef { __AssetRef(_nucleo: self) }

    public static func __fromCore(_ coreAsset: __AssetRef) -> ReverbMeshResource { coreAsset.__as(ReverbMeshResource.self) }
}

extension ReverbMeshResource {
    /// os triângulos da malha no espaço do recurso; cada parte leva o índice de material dela
    @MainActor
    convenience public init(from mesh: MeshResource) throws {
        var pts: [SIMD3<Float>] = []
        var tris: [UInt32] = []
        var mats: [UInt32] = []
        let c = mesh.contents
        var usos: [(simd_float4x4, MeshResource.Model)] = []
        if c.instances.isEmpty {
            for m in c.models { usos.append((matrix_identity_float4x4, m)) }
        } else {
            for inst in c.instances { if let m = c.models[inst.model] { usos.append((inst.transform, m)) } }
        }
        for (t, m) in usos {
            for p in m.parts {
                let base = UInt32(pts.count)
                for v in p.positions { pts.append(_rkAplicarPonto(t, v)) }
                guard let idx = p.triangleIndices else { continue }
                for i in idx { tris.append(base + i) }
                mats.append(contentsOf: Array(repeating: UInt32(Swift.max(0, p.materialIndex)), count: idx.count / 3))
            }
        }
        guard !tris.isEmpty else { throw _RKErro("ReverbMeshResource: a malha não tem triângulos") }
        try self.init(positions: pts, triangleIndices: tris, materials: mats)
    }

    /// um plano de largura (x) por profundidade (z) em y = 0, com a face para cima
    public static func plane(width: Float, depth: Float) -> Self {
        let x = width / 2, z = depth / 2
        let p: [SIMD3<Float>] = [[-x, 0, -z], [x, 0, -z], [x, 0, z], [-x, 0, z]]
        return try! Self(positions: p, triangleIndices: [0, 2, 1, 0, 3, 2], materials: [0, 0])
    }

    /// caixa fechada com as faces para fora (um objeto que reflete o som de fora)
    public static func box(size: SIMD3<Float>) -> Self {
        try! Self(positions: _rkCantosCaixa(size), triangleIndices: _rkFacesCaixa(paraDentro: false), materials: Array(repeating: 0, count: 12))
    }

    /// sala retangular com as faces para dentro (o ouvinte fica no interior)
    public static func shoebox(size: SIMD3<Float>) -> Self {
        try! Self(positions: _rkCantosCaixa(size), triangleIndices: _rkFacesCaixa(paraDentro: true), materials: Array(repeating: 0, count: 12))
    }
}

internal func _rkCantosCaixa(_ s: SIMD3<Float>) -> [SIMD3<Float>] {
    let h = s / 2
    return [[-h.x, -h.y, -h.z], [h.x, -h.y, -h.z], [h.x, h.y, -h.z], [-h.x, h.y, -h.z],
            [-h.x, -h.y, h.z], [h.x, -h.y, h.z], [h.x, h.y, h.z], [-h.x, h.y, h.z]]
}

/// 12 triângulos anti-horários vistos de fora; para dentro, a ordem de cada um se inverte
internal func _rkFacesCaixa(paraDentro: Bool) -> [UInt32] {
    let fora: [UInt32] = [0, 3, 2, 0, 2, 1, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4, 3, 7, 6, 3, 6, 2, 0, 4, 7, 0, 7, 3, 1, 2, 6, 1, 6, 5]
    guard paraDentro else { return fora }
    var r: [UInt32] = []
    for t in stride(from: 0, to: fora.count, by: 3) { r.append(contentsOf: [fora[t], fora[t + 2], fora[t + 1]]) }
    return r
}

extension ReverbMeshResource: Hashable {
    public static func == (lhs: ReverbMeshResource, rhs: ReverbMeshResource) -> Bool { lhs === rhs }

    final public func hash(into hasher: inout Hasher) { hasher.combine(_rkID) }
}

// MARK: - Reverb.simulated

/// a reverberação simulada: a malha acústica e os materiais citados pelos índices de material dos triângulos
internal struct _RKReverbSimulada: Hashable, @unchecked Sendable {
    let malha: ReverbMeshResource
    /// os Audio.Material (macOS 27), guardados sem o tipo para o caso do enum não depender da disponibilidade
    let materiais: [AnyHashable]
}

@available(macOS 27.0, *)
extension Reverb {
    public static func simulated(mesh: ReverbMeshResource, materials: [Audio.Material] = [.default]) -> Reverb {
        Reverb(_rkTipo: .simulado(_RKReverbSimulada(malha: mesh, materiais: (materials.isEmpty ? [Audio.Material.default] : materials).map { AnyHashable($0) })))
    }
}
