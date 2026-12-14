// mOS — RealityFoundation, onda 10 (grupo B): esqueletos como recurso (macOS 27). SkeletonResource com Joint (árvore
// montada pelo JointBuilder), BlendMask e AnimationEvaluation; o esqueleto a partir de MeshResource.Skeleton;
// IKRig(named:rootJoint:); RetargetingConfiguration (casamento automático de juntas pelo nome, bípede e quadrúpede); e
// o processamento de SampledAnimation<JointTransforms> (remover a animação de uma junta, extrair o movimento da raiz,
// converter em aditiva e redirecionar para outro esqueleto). Assinaturas do .swiftinterface do SDK; tudo em memória,
// na CPU. Os nomes de junta das animações seguem o RealityKit: o caminho desde a raiz, separado por "/".
import Foundation
import simd

// MARK: - SkeletonResource

final public class SkeletonResource: Resource, @unchecked Sendable {
    final public let name: String
    final public let animationEvaluation: SkeletonResource.AnimationEvaluation
    internal let _rkRaiz: SkeletonResource.Joint

    @resultBuilder
    public struct JointBuilder {
        public static func buildExpression(_ expression: SkeletonResource.Joint) -> [SkeletonResource.Joint] { [expression] }

        public static func buildExpression(_ expression: [SkeletonResource.Joint]) -> [SkeletonResource.Joint] { expression }

        public static func buildBlock(_ children: [SkeletonResource.Joint]...) -> [SkeletonResource.Joint] { children.flatMap { $0 } }
    }

    public struct Joint: Identifiable, Sendable {
        public typealias ID = String

        public let name: String
        public var restPoseTransform: Transform
        public let children: [SkeletonResource.Joint]

        public var id: String { name }

        /// o nome não pode ser vazio nem conter "/" (o separador dos caminhos), e os filhos não repetem nome
        public init(_ name: String, restPoseTransform: Transform = .identity, @SkeletonResource.JointBuilder children: () throws -> [SkeletonResource.Joint] = { [] }) throws {
            guard !name.isEmpty else { throw _RKErro("SkeletonResource.Joint: o nome da junta é vazio") }
            guard !name.contains("/") else { throw _RKErro("SkeletonResource.Joint: o nome '\(name)' contém '/'") }
            let filhos = try children()
            var vistos: Set<String> = []
            for f in filhos where !vistos.insert(f.name).inserted {
                throw _RKErro("SkeletonResource.Joint: '\(name)' tem dois filhos chamados '\(f.name)'")
            }
            self.name = name
            self.restPoseTransform = restPoseTransform
            self.children = filhos
        }
    }

    public struct BlendMask: Identifiable, Sendable {
        public typealias ID = String

        public let name: String
        public var jointWeights: [String: Float]

        public var id: String { name }

        public init(name: String, jointWeights: [String: Float]) {
            self.name = name
            self.jointWeights = jointWeights
        }
    }

    public struct AnimationEvaluation: Sendable {
        public let ikResources: [IKResource]
        public let blendMasks: [SkeletonResource.BlendMask]

        public init(ikResources: [IKResource] = [], blendMasks: [SkeletonResource.BlendMask] = []) {
            self.ikResources = ikResources
            self.blendMasks = blendMasks
        }
    }

    final public var rootJoint: SkeletonResource.Joint { _rkRaiz }

    /// confere a árvore inteira: nomes únicos no esqueleto, máscaras com nomes únicos, juntas existentes e pesos em 0...1
    public init(named name: String, rootJoint: SkeletonResource.Joint, animationEvaluation: SkeletonResource.AnimationEvaluation = .init()) throws {
        let juntas = _rkAchatarJuntas(rootJoint)
        var nomes: Set<String> = []
        for j in juntas where !nomes.insert(j.junta.name).inserted {
            throw _RKErro("SkeletonResource '\(name)': a junta '\(j.junta.name)' aparece mais de uma vez")
        }
        var mascaras: Set<String> = []
        for m in animationEvaluation.blendMasks {
            guard mascaras.insert(m.name).inserted else { throw _RKErro("SkeletonResource '\(name)': duas máscaras chamadas '\(m.name)'") }
            for (junta, peso) in m.jointWeights {
                guard nomes.contains(junta) else { throw _RKErro("SkeletonResource '\(name)': a máscara '\(m.name)' cita a junta inexistente '\(junta)'") }
                guard peso >= 0, peso <= 1 else { throw _RKErro("SkeletonResource '\(name)': peso \(peso) fora de 0...1 na máscara '\(m.name)'") }
            }
        }
        self.name = name
        self.animationEvaluation = animationEvaluation
        _rkRaiz = rootJoint
    }

    /// as juntas na ordem de profundidade, com o índice do pai e o caminho desde a raiz
    internal var _rkJuntas: [(junta: SkeletonResource.Joint, pai: Int?, caminho: String)] { _rkAchatarJuntas(_rkRaiz) }
}

internal func _rkAchatarJuntas(_ raiz: SkeletonResource.Joint) -> [(junta: SkeletonResource.Joint, pai: Int?, caminho: String)] {
    var lista: [(junta: SkeletonResource.Joint, pai: Int?, caminho: String)] = []
    func visitar(_ j: SkeletonResource.Joint, _ pai: Int?, _ prefixo: String) {
        let caminho = prefixo.isEmpty ? j.name : prefixo + "/" + j.name
        lista.append((j, pai, caminho))
        let eu = lista.count - 1
        for f in j.children { visitar(f, eu, caminho) }
    }
    visitar(raiz, nil, "")
    return lista
}

extension SkeletonResource {
    /// monta a árvore a partir dos índices de pai; o esqueleto precisa de uma única raiz
    convenience public init(from skeleton: MeshResource.Skeleton) throws {
        let js = skeleton.joints
        guard !js.isEmpty else { throw _RKErro("SkeletonResource: o esqueleto '\(skeleton.id)' não tem juntas") }
        var filhos: [[Int]] = Array(repeating: [], count: js.count)
        var raizes: [Int] = []
        for (i, j) in js.enumerated() {
            if let p = j.parentIndex {
                guard p >= 0, p < js.count, p != i else { throw _RKErro("SkeletonResource: a junta '\(j.name)' tem pai inválido (\(p))") }
                filhos[p].append(i)
            } else {
                raizes.append(i)
            }
        }
        guard raizes.count == 1, let r = raizes.first else {
            throw _RKErro("SkeletonResource: o esqueleto '\(skeleton.id)' tem \(raizes.count) raízes; é preciso uma")
        }
        var visitados = 0
        func montar(_ i: Int) throws -> SkeletonResource.Joint {
            visitados += 1
            guard visitados <= js.count else { throw _RKErro("SkeletonResource: ciclo nos pais do esqueleto '\(skeleton.id)'") }
            // os nomes do MeshResource são caminhos: fica só o último trecho
            let nome = js[i].name.split(separator: "/").last.map(String.init) ?? js[i].name
            let sub = try filhos[i].map { try montar($0) }
            return try SkeletonResource.Joint(nome, restPoseTransform: js[i].restPoseTransform) { sub }
        }
        try self.init(named: skeleton.id, rootJoint: montar(r))
    }
}

// MARK: - IKRig a partir da árvore

extension IKRig {
    public init(named name: String, rootJoint: SkeletonResource.Joint) throws {
        var juntas: [IKRig.Joint] = []
        var nomes: Set<String> = []
        func visitar(_ j: SkeletonResource.Joint, _ pai: IKRig.Joint.ID?) throws {
            guard nomes.insert(j.name).inserted else { throw _RKErro("IKRig '\(name)': a junta '\(j.name)' aparece mais de uma vez") }
            let n = IKRig.Joint(name: j.name, parentID: pai, restTransform: j.restPoseTransform)
            juntas.append(n)
            for f in j.children { try visitar(f, n.id) }
        }
        try visitar(rootJoint, nil)
        maxIterations = 120
        globalFkWeight = 1
        globalLimitsWeight = 1
        joints = JointCollection(_rkItens: juntas)
        constraints = ConstraintsCollection([])
    }
}

// MARK: - RetargetingConfiguration

/// o nome de junta reduzido para o casamento: sem prefixo de espaço de nomes, só letras e dígitos, lado como l/r
internal func _rkNomeCanonico(_ nome: String) -> String {
    var s = nome.split(separator: "/").last.map(String.init) ?? nome
    if let i = s.lastIndex(where: { $0 == ":" || $0 == "|" }) { s = String(s[s.index(after: i)...]) }
    s = s.lowercased()
    for (de, para) in [("left", "l"), ("right", "r")] { s = s.replacingOccurrences(of: de, with: para) }
    return String(s.unicodeScalars.filter { CharacterSet.alphanumerics.contains($0) }.map(Character.init))
}

/// a altura do esqueleto na pose de repouso (maior distância da raiz no espaço do modelo), para escalar a translação
internal func _rkAlturaEsqueleto(_ s: SkeletonResource) -> Float {
    let js = s._rkJuntas
    var mundo: [simd_float4x4] = []
    var maior: Float = 0
    for j in js {
        let m = j.pai.map { mundo[$0] * j.junta.restPoseTransform.matrix } ?? j.junta.restPoseTransform.matrix
        mundo.append(m)
        let p = SIMD3<Float>(m.columns.3.x, m.columns.3.y, m.columns.3.z)
        maior = Swift.max(maior, simd_length(p))
    }
    return maior
}

public class RetargetingConfiguration {
    internal let _rkFonte: SkeletonResource
    internal let _rkDestino: SkeletonResource
    internal let _rkTransformFonte: Transform
    internal let _rkTransformDestino: Transform
    /// nome da junta do destino → nome da junta da fonte
    internal let _rkMapa: [String: String]
    internal let _rkDesvios: [String: simd_quatf]

    internal init(fonte: SkeletonResource, transformFonte: Transform, destino: SkeletonResource, transformDestino: Transform, mapa: [String: String], desvios: [String: simd_quatf]) {
        _rkFonte = fonte
        _rkDestino = destino
        _rkTransformFonte = transformFonte
        _rkTransformDestino = transformDestino
        _rkMapa = mapa
        _rkDesvios = desvios
    }

    public var sourceSkeleton: SkeletonResource { _rkFonte }

    public var targetSkeleton: SkeletonResource { _rkDestino }

    public static func automatchBiped(_ sourceSkeleton: SkeletonResource, to targetSkeleton: SkeletonResource, jointOffsets: [String: simd_quatf] = [:]) throws -> RetargetingConfiguration {
        try _rkCasar(sourceSkeleton, .identity, targetSkeleton, .identity, jointOffsets, tipo: "bípede")
    }

    public static func automatchBiped(_ sourceSkeleton: SkeletonResource, sourceTransform: Transform = .identity, to targetSkeleton: SkeletonResource, targetTransform: Transform = .identity, jointOffsets: [String: simd_quatf] = [:]) throws -> RetargetingConfiguration {
        try _rkCasar(sourceSkeleton, sourceTransform, targetSkeleton, targetTransform, jointOffsets, tipo: "bípede")
    }

    public static func automatchQuadruped(_ sourceSkeleton: SkeletonResource, sourceTransform: Transform = .identity, to targetSkeleton: SkeletonResource, targetTransform: Transform = .identity, jointOffsets: [String: simd_quatf] = [:]) throws -> RetargetingConfiguration {
        try _rkCasar(sourceSkeleton, sourceTransform, targetSkeleton, targetTransform, jointOffsets, tipo: "quadrúpede")
    }

    /// casa as juntas pelo nome canônico; as raízes casam sempre. Sem nenhuma outra junta em comum, não há como redirecionar
    internal static func _rkCasar(_ f: SkeletonResource, _ tf: Transform, _ d: SkeletonResource, _ td: Transform, _ desvios: [String: simd_quatf], tipo: String) throws -> RetargetingConfiguration {
        let jf = f._rkJuntas
        let jd = d._rkJuntas
        var porNome: [String: String] = [:]
        for j in jf { porNome[_rkNomeCanonico(j.junta.name)] = porNome[_rkNomeCanonico(j.junta.name)] ?? j.junta.name }
        var mapa: [String: String] = [:]
        for j in jd {
            if let n = porNome[_rkNomeCanonico(j.junta.name)] { mapa[j.junta.name] = n }
        }
        mapa[d._rkRaiz.name] = f._rkRaiz.name
        guard mapa.count > 1 || (jf.count == 1 && jd.count == 1) else {
            throw _RKErro("RetargetingConfiguration: nenhuma junta do esqueleto \(tipo) '\(d.name)' casa com '\(f.name)'")
        }
        let nomesDestino = Set(jd.map { $0.junta.name })
        for k in desvios.keys where !nomesDestino.contains(k) {
            throw _RKErro("RetargetingConfiguration: o desvio cita a junta inexistente '\(k)' em '\(d.name)'")
        }
        return RetargetingConfiguration(fonte: f, transformFonte: tf, destino: d, transformDestino: td, mapa: mapa, desvios: desvios)
    }
}

// MARK: - operações sobre animações de esqueleto

extension SampledAnimation where Value == JointTransforms {
    public struct SkeletalAnimationOperation {
        public struct RootMotionOptions: OptionSet {
            public let rawValue: UInt16

            public init(rawValue: UInt16) { self.rawValue = rawValue }

            public static let translationX = RootMotionOptions(rawValue: 1 << 0)
            public static let translationY = RootMotionOptions(rawValue: 1 << 1)
            public static let translationZ = RootMotionOptions(rawValue: 1 << 2)
            public static let rotationX = RootMotionOptions(rawValue: 1 << 3)
            public static let rotationY = RootMotionOptions(rawValue: 1 << 4)
            public static let rotationZ = RootMotionOptions(rawValue: 1 << 5)
            public static let translationXZ: RootMotionOptions = [.translationX, .translationZ]
            public static let extractAll: RootMotionOptions = [.translationX, .translationY, .translationZ, .rotationX, .rotationY, .rotationZ]

            public typealias ArrayLiteralElement = RootMotionOptions
            public typealias Element = RootMotionOptions
            public typealias RawValue = UInt16
        }

        internal enum _Tipo {
            case extrairRaiz(String, RootMotionOptions, Transform?)
            case remover(String)
            case aditivaSobre(AnimationResource)
            case aditivaRepouso
            case aditivaPrimeira
        }

        internal let _rkTipo: _Tipo

        public static func extractRootMotion(jointName: String, options: RootMotionOptions = .translationXZ, lockPosition: Transform? = nil) -> SkeletalAnimationOperation {
            SkeletalAnimationOperation(_rkTipo: .extrairRaiz(jointName, options, lockPosition))
        }

        public static func removeAnimation(for jointName: String) -> SkeletalAnimationOperation {
            SkeletalAnimationOperation(_rkTipo: .remover(jointName))
        }

        public static func convertToAdditive(baseAnimation: AnimationResource) -> SkeletalAnimationOperation {
            SkeletalAnimationOperation(_rkTipo: .aditivaSobre(baseAnimation))
        }

        public static func convertToAdditiveUsingRestPose() -> SkeletalAnimationOperation {
            SkeletalAnimationOperation(_rkTipo: .aditivaRepouso)
        }

        public static func convertToAdditiveUsingFirstSample() -> SkeletalAnimationOperation {
            SkeletalAnimationOperation(_rkTipo: .aditivaPrimeira)
        }
    }

    /// o índice de uma junta pelo nome: o caminho inteiro ou só o último trecho
    internal func _rkIndiceJunta(_ nome: String) throws -> Int {
        if let i = _nomes.firstIndex(of: nome) { return i }
        if let i = _nomes.firstIndex(where: { $0.split(separator: "/").last.map(String.init) == nome }) { return i }
        throw _RKErro("SampledAnimation: a animação não tem a junta '\(nome)'")
    }

    public func processAndCreateAnimation(for skeleton: SkeletonResource? = nil, operations: [SkeletalAnimationOperation], name: String = "") throws -> any AnimationDefinition {
        var a = self
        if !name.isEmpty { a.name = name }
        var raiz: SampledAnimation<Transform>?
        for op in operations {
            switch op._rkTipo {
            case .remover(let junta):
                let i = try a._rkIndiceJunta(junta)
                let fixo = skeleton.flatMap { s in s._rkJuntas.first { $0.junta.name == junta || $0.caminho == junta }?.junta.restPoseTransform }
                    ?? a._quadros.first.flatMap { i < $0.count ? $0[i] : nil } ?? .identity
                for q in a._quadros.indices where i < a._quadros[q].count { a._quadros[q][i] = fixo }
            case .extrairRaiz(let junta, let opcoes, let trava):
                let i = try a._rkIndiceJunta(junta)
                raiz = a._rkExtrairRaiz(i, opcoes, trava)
            case .aditivaPrimeira:
                guard let primeiro = a._quadros.first else { break }
                a._quadros = a._quadros.map { primeiro.__rk_invertAndCombineForAnimation(with: $0) }
                a.additive = true
            case .aditivaRepouso:
                guard let s = skeleton else {
                    throw _RKErro("SampledAnimation: convertToAdditiveUsingRestPose precisa do esqueleto (for:)")
                }
                let js = s._rkJuntas
                let repouso = JointTransforms(a._nomes.map { n in
                    let curto = n.split(separator: "/").last.map(String.init) ?? n
                    return js.first { $0.caminho == n || $0.junta.name == curto }?.junta.restPoseTransform ?? .identity
                })
                a._quadros = a._quadros.map { repouso.__rk_invertAndCombineForAnimation(with: $0) }
                a.additive = true
            case .aditivaSobre(let recurso):
                guard let base = recurso._definicao as? SampledAnimation<JointTransforms>, !base._quadros.isEmpty else {
                    throw _RKErro("SampledAnimation: a animação de base do convertToAdditive não é de juntas amostradas")
                }
                // a base é lida junta a junta pelo nome; juntas que ela não tem ficam relativas à identidade
                let mapa = a._nomes.map { n in base._nomes.firstIndex(of: n) }
                a._quadros = a._quadros.enumerated().map { (q, quadro) in
                    let b = base._quadros[Swift.min(q, base._quadros.count - 1)]
                    let ref = JointTransforms(mapa.map { m in m.flatMap { $0 < b.count ? b[$0] : nil } ?? .identity })
                    return ref.__rk_invertAndCombineForAnimation(with: quadro)
                }
                a.additive = true
            }
        }
        guard let r = raiz else { return a }
        return AnimationGroup(group: [a, r], name: a.name, repeatMode: a.repeatMode, fillMode: a.fillMode)
    }

    /// tira da junta o movimento escolhido (relativo ao primeiro quadro) e o devolve numa trilha de movimento da raiz
    internal mutating func _rkExtrairRaiz(_ i: Int, _ op: SkeletalAnimationOperation.RootMotionOptions, _ trava: Transform?) -> SampledAnimation<Transform> {
        guard let q0 = _quadros.first, i < q0.count else {
            return SampledAnimation<Transform>(frames: [], frameInterval: frameInterval, bindTarget: .rootMotion)
        }
        let inicio = q0[i]
        let fixo = trava ?? inicio
        var trilha: [Transform] = []
        for q in _quadros.indices where i < _quadros[q].count {
            var t = _quadros[q][i]
            var m = Transform.identity
            let d = t.translation - inicio.translation
            if op.contains(.translationX) { m.translation.x = d.x; t.translation.x = fixo.translation.x }
            if op.contains(.translationY) { m.translation.y = d.y; t.translation.y = fixo.translation.y }
            if op.contains(.translationZ) { m.translation.z = d.z; t.translation.z = fixo.translation.z }
            // a rotação extraída é a torção em torno de cada eixo escolhido, na ordem Y, X, Z
            let delta = (t.rotation * inicio.rotation.inverse).normalized
            var extraida = simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)
            for (opcao, eixo) in [(SkeletalAnimationOperation.RootMotionOptions.rotationY, SIMD3<Float>(0, 1, 0)), (.rotationX, SIMD3<Float>(1, 0, 0)), (.rotationZ, SIMD3<Float>(0, 0, 1))] where op.contains(opcao) {
                let resto = (extraida.inverse * delta).normalized
                extraida = (extraida * _rkTorcao(resto, eixo)).normalized
            }
            m.rotation = extraida
            t.rotation = (extraida.inverse * t.rotation).normalized
            _quadros[q][i] = t
            trilha.append(m)
        }
        return SampledAnimation<Transform>(frames: trilha, name: name.isEmpty ? "rootMotion" : name + ".rootMotion", tweenMode: tweenMode, frameInterval: frameInterval, bindTarget: .rootMotion, repeatMode: repeatMode, fillMode: fillMode)
    }

    /// redireciona as rotações locais: a diferença da fonte para a pose de repouso dela vai sobre o repouso do destino
    public func processAndCreateAnimation(retargeting config: RetargetingConfiguration, operations: [SkeletalAnimationOperation] = [], name: String = "") throws -> any AnimationDefinition {
        let fonte = config._rkFonte._rkJuntas
        let destino = config._rkDestino._rkJuntas
        let escala: Float = {
            let a = _rkAlturaEsqueleto(config._rkFonte)
            let b = _rkAlturaEsqueleto(config._rkDestino)
            return a > 0 && b > 0 ? b / a : 1
        }()
        // para cada junta do destino: o índice na animação e o repouso da fonte
        var fontes: [(indice: Int, repouso: Transform)?] = []
        for j in destino {
            guard let nf = config._rkMapa[j.junta.name], let jf = fonte.first(where: { $0.junta.name == nf }) else {
                fontes.append(nil)
                continue
            }
            let i = _nomes.firstIndex(of: jf.caminho) ?? _nomes.firstIndex { ($0.split(separator: "/").last.map(String.init) ?? $0) == nf }
            fontes.append(i.map { ($0, jf.junta.restPoseTransform) })
        }
        guard fontes.contains(where: { $0 != nil }) else {
            throw _RKErro("SampledAnimation: nenhuma junta da animação casa com o esqueleto '\(config._rkDestino.name)'")
        }
        let quadros: [JointTransforms] = _quadros.map { quadro in
            JointTransforms(destino.enumerated().map { (k, j) -> Transform in
                var t = j.junta.restPoseTransform
                guard let f = fontes[k], f.indice < quadro.count else { return t }
                let s = quadro[f.indice]
                let delta = (s.rotation * f.repouso.rotation.inverse).normalized
                t.rotation = (delta * t.rotation).normalized
                if let d = config._rkDesvios[j.junta.name] { t.rotation = (t.rotation * d).normalized }
                // só a raiz leva a translação animada, escalada pela razão das alturas
                if j.pai == nil {
                    t.translation = j.junta.restPoseTransform.translation + (s.translation - f.repouso.translation) * escala
                }
                return t
            })
        }
        var a = SampledAnimation<JointTransforms>(jointNames: destino.map { $0.caminho }, frames: quadros, name: name.isEmpty ? self.name : name, tweenMode: tweenMode, frameInterval: frameInterval, isAdditive: additive, isScaleAnimated: _escala, isRotationAnimated: _rotacao, isTranslationAnimated: _translacao, bindTarget: bindTarget, blendLayer: blendLayer, repeatMode: repeatMode, fillMode: fillMode, trimStart: trimStart, trimEnd: trimEnd, trimDuration: trimDuration, offset: offset, delay: delay, speed: speed)
        a.start = start
        return try a.processAndCreateAnimation(for: config._rkDestino, operations: operations, name: name)
    }
}

/// a componente de torção de q em torno do eixo (decomposição balanço-torção)
internal func _rkTorcao(_ q: simd_quatf, _ eixo: SIMD3<Float>) -> simd_quatf {
    let p = simd_dot(q.imag, eixo) * eixo
    let t = simd_quatf(ix: p.x, iy: p.y, iz: p.z, r: q.real)
    let n = simd_length(t.vector)
    return n > 1e-6 ? simd_quatf(vector: t.vector / n) : simd_quatf(ix: 0, iy: 0, iz: 0, r: 1)
}
