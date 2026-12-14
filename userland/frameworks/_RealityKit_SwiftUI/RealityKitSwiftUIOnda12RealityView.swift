// mOS — _RealityKit_SwiftUI, onda 12: a RealityView do macOS e o conteúdo dela (RealityViewCameraContent).
// A vista guarda uma Scene própria com uma âncora raiz; make roda uma vez numa task (o placeholder aparece até ele
// terminar) e update roda a cada atualização da vista. A câmera é a primeira PerspectiveCamera ativa do conteúdo ou,
// sem ela, a câmera virtual em (0, 0, 2) olhando para -z com 60° de campo vertical (a mesma do ARView do macOS).
// project/unproject/ray/hitTest fazem a conta de câmera perspectiva no espaço do SwiftUI (origem no canto superior
// esquerdo, y para baixo) e o hitTest usa o Scene.raycast do RealityFoundation. Os controles de câmera
// (realityViewCameraControls) movem essa câmera com o arrasto.
// O mOS não tem o motor de renderização do RealityKit: a vista ocupa o espaço e não desenha as entidades.
// Assinaturas do .swiftinterface do SDK (macOS 27.2). Fica de fora: RealityViewPostProcessEffect.effect(_:) (o protocolo
// PostProcessEffect não existe no RealityFoundation do mOS) e MeshResource(extruding:) (sem ShapeExtrusionOptions).
public import OpenSwiftUI
public import Foundation
public import CoreGraphics
@_exported public import RealityKit
@_spi(RealityKit) public import RealityFoundation
public import simd
import Darwin

// MARK: - estado compartilhado de uma RealityView

/// o que uma RealityView guarda entre as atualizações: a cena, a âncora raiz e a câmera
internal final class _RKSUIEstado: @unchecked Sendable {
    let cena: RealityFoundation.Scene
    let raiz: AnchorEntity
    let entidadeAmbiente: Entity
    var camera: RealityViewCamera = .virtual
    var alvo: Entity?
    var ambiente: RealityViewEnvironment = .default
    var efeitos = RealityViewRenderingEffects()
    var tamanho: CGSize = .zero
    var quadroGlobal: CGRect = .zero
    var poseVirtual: simd_float4x4
    var assinaturas: [EventSubscription] = []
    var centralizado = false

    @MainActor init() {
        cena = Scene.__testInit(name: "RealityView")
        raiz = AnchorEntity(world: SIMD3<Float>(0, 0, 0))
        entidadeAmbiente = Entity()
        entidadeAmbiente.name = "RealityKitEnvironment"
        var m = matrix_identity_float4x4
        m.columns.3 = SIMD4<Float>(0, 0, 2, 1)
        poseVirtual = m
        cena.addAnchor(raiz)
        _RKSUIRegistro.registrar(self)
    }

    deinit {
        for a in assinaturas { a.cancel() }
    }

    @MainActor func aplicarAmbiente() {
        let fonte: ImageBasedLightComponent.Source
        switch ambiente._rkValor {
        case .padrao: fonte = .none
        case .ceu(let r): fonte = .single(r)
        }
        entidadeAmbiente.components.set(ImageBasedLightComponent(source: fonte, intensityExponent: 0))
    }

    @MainActor func todasEntidades() -> [Entity] {
        var saida: [Entity] = []
        func visitar(_ e: Entity) {
            saida.append(e)
            for f in e.children { visitar(f) }
        }
        visitar(raiz)
        return saida
    }

    /// (pose da câmera na cena, tangente do meio campo vertical)
    @MainActor func camaraAtual() -> (simd_float4x4, Float) {
        for e in todasEntidades() where e.isActive {
            if let c = e.components[PerspectiveCameraComponent.self] {
                var tv = tanf(c.fieldOfViewInDegrees * .pi / 360)
                if c.fieldOfViewOrientation == .horizontal { tv /= aspecto }
                return (e.transformMatrix(relativeTo: nil), tv)
            }
        }
        return (poseVirtual, tanf(Float.pi / 6))
    }

    var aspecto: Float { tamanho.height > 0 ? Float(tamanho.width / tamanho.height) : 1 }

    /// ponto num espaço do SwiftUI para o espaço local da vista
    func paraLocal(_ p: CGPoint, _ espaco: some CoordinateSpaceProtocol) -> CGPoint {
        if case .global = espaco.coordinateSpace {
            return CGPoint(x: p.x - quadroGlobal.minX, y: p.y - quadroGlobal.minY)
        }
        return p
    }

    func deLocal(_ p: CGPoint, _ espaco: some CoordinateSpaceProtocol) -> CGPoint {
        if case .global = espaco.coordinateSpace {
            return CGPoint(x: p.x + quadroGlobal.minX, y: p.y + quadroGlobal.minY)
        }
        return p
    }

    /// o raio da câmera pelo ponto local da vista, no espaço da cena
    @MainActor func raio(_ local: CGPoint) -> (SIMD3<Float>, SIMD3<Float>)? {
        guard tamanho.width > 0, tamanho.height > 0 else { return nil }
        let (m, tv) = camaraAtual()
        let nx = Float(local.x / tamanho.width) * 2 - 1
        let ny = 1 - Float(local.y / tamanho.height) * 2
        let dc = simd_normalize(SIMD3<Float>(nx * tv * aspecto, ny * tv, -1))
        let d4 = m * SIMD4<Float>(dc.x, dc.y, dc.z, 0)
        return (SIMD3<Float>(m.columns.3.x, m.columns.3.y, m.columns.3.z), simd_normalize(SIMD3<Float>(d4.x, d4.y, d4.z)))
    }

    @MainActor func projetar(_ p: SIMD3<Float>) -> CGPoint? {
        guard tamanho.width > 0, tamanho.height > 0 else { return nil }
        let (m, tv) = camaraAtual()
        let pc = m.inverse * SIMD4<Float>(p.x, p.y, p.z, 1)
        let z = -pc.z
        if z <= 0 { return nil }
        let nx = (pc.x / z) / (tv * aspecto)
        let ny = (pc.y / z) / tv
        return CGPoint(x: CGFloat((nx + 1) * 0.5) * tamanho.width, y: CGFloat((1 - ny) * 0.5) * tamanho.height)
    }

    @MainActor func contexto() -> __RealityCoordinateSpaceContext {
        __RealityCoordinateSpaceContext(__camera: camaraAtual().0)
    }

    @MainActor func batidas(_ local: CGPoint, _ query: CollisionCastQueryType, _ mask: CollisionGroup) -> [CollisionCastHit] {
        guard let (o, d) = raio(local) else { return [] }
        return cena.raycast(origin: o, direction: d, length: 1000, query: query, mask: mask, relativeTo: nil)
    }

    /// os controles de câmera: arrasto em pontos aplicado à câmera virtual
    @MainActor func arrastar(_ dx: CGFloat, _ dy: CGFloat, _ controles: CameraControls) {
        let ax = Float(dx) * 0.01, ay = Float(dy) * 0.01
        let centro = alvo?.position(relativeTo: nil) ?? SIMD3<Float>(0, 0, 0)
        var m = poseVirtual
        let pos = SIMD3<Float>(m.columns.3.x, m.columns.3.y, m.columns.3.z)
        if controles.__orbita {
            let q = simd_quatf(angle: -ax, axis: SIMD3<Float>(0, 1, 0)) *
                simd_quatf(angle: -ay, axis: simd_normalize(SIMD3<Float>(m.columns.0.x, m.columns.0.y, m.columns.0.z)))
            let novaPos = centro + q.act(pos - centro)
            m = _rksuiOlhar(de: novaPos, para: centro)
        } else if controles.__gira {
            let r = simd_float4x4(simd_quatf(angle: -ax, axis: SIMD3<Float>(0, 1, 0))) *
                simd_float4x4(simd_quatf(angle: -ay, axis: SIMD3<Float>(1, 0, 0)))
            var giro = m
            giro.columns.3 = SIMD4<Float>(0, 0, 0, 1)
            giro = r * giro
            giro.columns.3 = m.columns.3
            m = giro
        } else if controles.__desloca {
            let dist = Swift.max(simd_length(pos - centro), 0.1)
            let dx3 = SIMD3<Float>(m.columns.0.x, m.columns.0.y, m.columns.0.z) * (-ax * dist * 0.5)
            let dy3 = SIMD3<Float>(m.columns.1.x, m.columns.1.y, m.columns.1.z) * (ay * dist * 0.5)
            m.columns.3 += SIMD4<Float>(dx3.x + dy3.x, dx3.y + dy3.y, dx3.z + dy3.z, 0)
        } else if controles.__aproxima {
            let frente = simd_normalize(centro - pos)
            let dist = simd_length(centro - pos)
            let passo = Swift.min(ay * Swift.max(dist, 0.1), dist - 0.01)
            m.columns.3 += SIMD4<Float>(frente.x * passo, frente.y * passo, frente.z * passo, 0)
        }
        poseVirtual = m
    }
}

/// a matriz de uma câmera em `de` olhando para `para`, com y para cima
internal func _rksuiOlhar(de o: SIMD3<Float>, para alvo: SIMD3<Float>) -> simd_float4x4 {
    var z = o - alvo
    if simd_length(z) < 1e-6 { z = SIMD3<Float>(0, 0, 1) }
    z = simd_normalize(z)
    var x = simd_cross(SIMD3<Float>(0, 1, 0), z)
    if simd_length(x) < 1e-6 { x = SIMD3<Float>(1, 0, 0) }
    x = simd_normalize(x)
    let y = simd_cross(z, x)
    return simd_float4x4(SIMD4<Float>(x, 0), SIMD4<Float>(y, 0), SIMD4<Float>(z, 0), SIMD4<Float>(o, 1))
}

/// a caixa que o @State da RealityView guarda: o estado nasce no primeiro acesso, no ator principal
internal final class _RKSUICaixa: @unchecked Sendable {
    private var _estado: _RKSUIEstado?
    nonisolated init() {}

    @MainActor func obter() -> _RKSUIEstado {
        if let e = _estado { return e }
        let e = _RKSUIEstado()
        _estado = e
        return e
    }
}

/// as RealityViews vivas, para os gestos que procuram a entidade sob o ponto
internal enum _RKSUIRegistro {
    nonisolated(unsafe) static var estados: [_RKSUIFraco] = []

    static func registrar(_ e: _RKSUIEstado) {
        estados.removeAll { $0.valor == nil }
        estados.append(_RKSUIFraco(valor: e))
    }

    static var vivos: [_RKSUIEstado] {
        estados.removeAll { $0.valor == nil }
        return estados.compactMap(\.valor)
    }
}

internal struct _RKSUIFraco {
    weak var valor: _RKSUIEstado?
}

// MARK: - opções de layout

public struct RealityViewLayoutOption: Equatable {
    internal let _rkValor: Int
    /// a vista ocupa o espaço oferecido e o conteúdo fica onde make o pôs
    public static let flexible: RealityViewLayoutOption = RealityViewLayoutOption(_rkValor: 0)
    /// o conteúdo é deslocado para que o centro dos limites visuais fique na origem
    public static let centered: RealityViewLayoutOption = RealityViewLayoutOption(_rkValor: 1)
    /// como centered, com a vista no tamanho ideal dela
    public static let fixedSize: RealityViewLayoutOption = RealityViewLayoutOption(_rkValor: 2)
    public static func == (a: RealityViewLayoutOption, b: RealityViewLayoutOption) -> Bool { a._rkValor == b._rkValor }
}

internal struct _RKSUIChaveLayout: EnvironmentKey {
    static let defaultValue: RealityViewLayoutOption = .flexible
}

internal struct _RKSUIChaveControles: EnvironmentKey {
    static let defaultValue: CameraControls = .none
}

extension EnvironmentValues {
    internal var _rksuiLayout: RealityViewLayoutOption {
        get { self[_RKSUIChaveLayout.self] }
        set { self[_RKSUIChaveLayout.self] = newValue }
    }

    /// os controles de câmera das RealityViews (o padrão é nenhum)
    public var realityViewCameraControls: CameraControls {
        get { self[_RKSUIChaveControles.self] }
        set { self[_RKSUIChaveControles.self] = newValue }
    }
}

extension View {
    @MainActor @preconcurrency public func realityViewLayoutBehavior(_ layoutOption: RealityViewLayoutOption) -> some View {
        environment(\._rksuiLayout, layoutOption)
    }

    @MainActor @preconcurrency public func realityViewCameraControls(_ controls: CameraControls) -> some View {
        environment(\.realityViewCameraControls, controls)
    }
}

// MARK: - câmera, ambiente e efeitos

public struct RealityViewCamera: Sendable {
    internal enum _Valor: Sendable { case virtual, rastreamento }
    internal let _rkValor: _Valor

    /// a câmera virtual da vista, que os controles de câmera movem
    public static var virtual: RealityViewCamera { RealityViewCamera(_rkValor: .virtual) }
}

extension RealityViewCamera {
    /// a câmera do dispositivo com rastreamento do mundo; no Mac não há sessão AR e a vista fica na câmera virtual
    public static var spatialTracking: RealityViewCamera { RealityViewCamera(_rkValor: .rastreamento) }
}

public struct RealityViewEnvironment: Sendable {
    internal enum _Valor: @unchecked Sendable {
        case padrao
        case ceu(EnvironmentResource)
    }
    internal let _rkValor: _Valor

    public static var `default`: RealityViewEnvironment { RealityViewEnvironment(_rkValor: .padrao) }

    public static func skybox(_ skybox: EnvironmentResource) -> RealityViewEnvironment {
        RealityViewEnvironment(_rkValor: .ceu(skybox))
    }
}

public struct RealityViewRenderingEffects: Sendable {
    public var motionBlur: RealityViewRenderingEffectMode = .default
    public var depthOfField: RealityViewRenderingEffectMode = .default
    public var cameraGrain: RealityViewRenderingEffectMode = .default
    public var antialiasing: AntialiasingMode = .multisample4X
    public var dynamicRange: RealityViewDynamicRange = .default
    public var customPostProcessing: RealityViewPostProcessEffect = .none
}

public struct RealityViewPostProcessEffect: Sendable {
    internal let _rkNenhum: Bool
    /// sem pós-processamento próprio
    public static var none: RealityViewPostProcessEffect { RealityViewPostProcessEffect(_rkNenhum: true) }
}

public struct RealityViewRenderingEffectMode: Hashable, Sendable {
    internal let _rkValor: Int
    public static var `default`: RealityViewRenderingEffectMode { RealityViewRenderingEffectMode(_rkValor: 0) }
    public static var enabled: RealityViewRenderingEffectMode { RealityViewRenderingEffectMode(_rkValor: 1) }
    public static var disabled: RealityViewRenderingEffectMode { RealityViewRenderingEffectMode(_rkValor: 2) }
    public static func == (a: RealityViewRenderingEffectMode, b: RealityViewRenderingEffectMode) -> Bool { a._rkValor == b._rkValor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_rkValor) }
}

public struct RealityViewDynamicRange: Hashable, Sendable {
    internal let _rkValor: Int
    public static var `default`: RealityViewDynamicRange { RealityViewDynamicRange(_rkValor: 0) }
    public static var standard: RealityViewDynamicRange { RealityViewDynamicRange(_rkValor: 1) }
    @usableFromInline internal static var _hdrRendering: RealityViewDynamicRange { RealityViewDynamicRange(_rkValor: 2) }
    public static func == (a: RealityViewDynamicRange, b: RealityViewDynamicRange) -> Bool { a._rkValor == b._rkValor }
    public func hash(into hasher: inout Hasher) { hasher.combine(_rkValor) }
}

// MARK: - coleção de entidades e o protocolo do conteúdo

/// as entidades de primeiro nível do conteúdo: os filhos da âncora raiz da RealityView
public struct RealityViewEntityCollection: EntityCollection {
    internal let _rkRaiz: Entity

    public typealias Element = Entity
    public typealias Index = Int
    public typealias Indices = DefaultIndices<RealityViewEntityCollection>
    public typealias Iterator = IndexingIterator<RealityViewEntityCollection>
    public typealias SubSequence = Slice<RealityViewEntityCollection>

    public var startIndex: Int { 0 }
    public var endIndex: Int { count }
    public var count: Int { MainActor.assumeIsolated { _rkRaiz.children.count } }

    public subscript(index: Int) -> Entity {
        MainActor.assumeIsolated { _rkRaiz.children[index] }
    }

    public func index(after i: Int) -> Int { i + 1 }

    public mutating func insert<S>(contentsOf sequence: S, beforeIndex index: Int) where S: Sequence, S.Element: Entity {
        let novos = Array(sequence)
        MainActor.assumeIsolated {
            var c = _rkRaiz.children
            c.insert(contentsOf: novos, beforeIndex: index)
        }
    }

    public mutating func append<S>(contentsOf sequence: S) where S: Sequence, S.Element: Entity {
        insert(contentsOf: sequence, beforeIndex: endIndex)
    }

    public mutating func remove(_ child: Entity) {
        MainActor.assumeIsolated {
            var c = _rkRaiz.children
            c.remove(child)
        }
    }

    public mutating func remove(at index: Int) {
        MainActor.assumeIsolated {
            var c = _rkRaiz.children
            c.remove(at: index)
        }
    }

    public mutating func removeAll() {
        MainActor.assumeIsolated {
            var c = _rkRaiz.children
            c.removeAll()
        }
    }

    public mutating func replaceAll<S>(_ children: S) where S: Sequence, S.Element: Entity {
        let novos = Array(children)
        MainActor.assumeIsolated {
            var c = _rkRaiz.children
            c.replaceAll(novos)
        }
    }
}

public protocol RealityViewContentProtocol {
    associatedtype Entities: EntityCollection
    var entities: Self.Entities { get nonmutating set }
    func subscribe<E>(to event: E.Type, on sourceObject: (any EventSource)?, componentType: (any Component.Type)?, _ handler: @escaping (E) -> Void) -> EventSubscription where E: Event
}

extension RealityViewContentProtocol {
    public func subscribe<E>(to event: E.Type, on sourceObject: (any EventSource)?, _ handler: @escaping (E) -> Void) -> EventSubscription where E: Event {
        subscribe(to: event, on: sourceObject, componentType: nil, handler)
    }

    public func subscribe<E>(to event: E.Type, componentType: (any Component.Type)? = nil, _ handler: @escaping (E) -> Void) -> EventSubscription where E: Event {
        subscribe(to: event, on: nil, componentType: componentType, handler)
    }

    public func add(_ entity: Entity) {
        var e = entities
        e.append(entity)
    }

    public func remove(_ entity: Entity) {
        var e = entities
        e.remove(entity)
    }
}

// MARK: - RealityViewCameraContent

public struct RealityViewCameraContent: RealityViewContentProtocol {
    internal let _rkEstado: _RKSUIEstado

    public typealias Entities = RealityViewEntityCollection

    public var entities: RealityViewEntityCollection {
        get { RealityViewEntityCollection(_rkRaiz: _rkEstado.raiz) }
        nonmutating set {
            if newValue._rkRaiz !== _rkEstado.raiz {
                let novos = Array(newValue)
                var c = RealityViewEntityCollection(_rkRaiz: _rkEstado.raiz)
                c.replaceAll(novos)
            }
        }
    }

    public var camera: RealityViewCamera {
        get { _rkEstado.camera }
        set { _rkEstado.camera = newValue }
    }

    /// a entidade em que a câmera virtual mira e em torno da qual os controles de órbita giram
    public var cameraTarget: Entity? {
        get { _rkEstado.alvo }
        set {
            _rkEstado.alvo = newValue
            if let alvo = newValue {
                MainActor.assumeIsolated {
                    let m = _rkEstado.poseVirtual
                    _rkEstado.poseVirtual = _rksuiOlhar(de: SIMD3<Float>(m.columns.3.x, m.columns.3.y, m.columns.3.z),
                                                       para: alvo.position(relativeTo: nil))
                }
            }
        }
    }

    public var environment: RealityViewEnvironment {
        get { _rkEstado.ambiente }
        set {
            _rkEstado.ambiente = newValue
            MainActor.assumeIsolated { _rkEstado.aplicarAmbiente() }
        }
    }

    public var audioListener: Entity? {
        get { MainActor.assumeIsolated { _rkEstado.cena.__audioListener } }
        set { MainActor.assumeIsolated { _rkEstado.cena.__audioListener = newValue } }
    }

    public var renderingEffects: RealityViewRenderingEffects {
        get { _rkEstado.efeitos }
        set { _rkEstado.efeitos = newValue }
    }

    public func subscribe<E>(to event: E.Type, on sourceObject: (any EventSource)?, componentType: (any Component.Type)?, _ handler: @escaping (E) -> Void) -> EventSubscription where E: Event {
        let s = EventSubscription(__tipo: event, on: sourceObject, componentType: componentType, handler)
        MainActor.assumeIsolated { s.subscribe(to: _rkEstado.cena) }
        _rkEstado.assinaturas.append(s)
        return s
    }
}

@MainActor extension RealityViewCameraContent {
    /// aplica as mudanças de body com a animação da transação atual e chama completion no fim
    @MainActor public func animate(body: () -> Void, completion: (() -> Void)? = nil) {
        _rksuiAnimar(entidades: _rkEstado.todasEntidades(), duracao: 0.35, body: body, completion: completion)
    }
}

/// muda as entidades com body e anima cada transformação que mudou da pose antiga até a nova
@MainActor internal func _rksuiAnimar(entidades: [Entity], duracao: TimeInterval, body: () -> Void, completion: (() -> Void)?) {
    let antes = entidades.map { ($0, $0.transform) }
    body()
    if duracao > 0 {
        for (e, t0) in antes {
            let t1 = e.transform
            if t1 != t0 {
                e.transform = t0
                _ = e.move(to: t1, relativeTo: e.parent, duration: duracao, timingFunction: .easeInOut)
            }
        }
    }
    if let completion {
        DispatchQueue.main.asyncAfter(deadline: .now() + duracao) { completion() }
    }
}

extension RealityViewCameraContent {
    @MainActor @preconcurrency public struct Body<Placeholder>: View where Placeholder: View {
        internal let _rkMake: @MainActor @Sendable (inout RealityViewCameraContent) async -> Void
        internal let _rkUpdate: (@MainActor (inout RealityViewCameraContent) -> Void)?
        internal let _rkPlaceholder: Placeholder
        @State internal var _rkCaixa = _RKSUICaixa()
        @State internal var _rkPronto = false
        @State internal var _rkUltimoArrasto: CGSize = .zero
        @Environment(\.realityViewCameraControls) internal var _rkControles
        @Environment(\._rksuiLayout) internal var _rkLayout

        nonisolated internal init(make: @escaping @MainActor @Sendable (inout RealityViewCameraContent) async -> Void,
                                  update: (@MainActor (inout RealityViewCameraContent) -> Void)?, placeholder: Placeholder) {
            _rkMake = make
            _rkUpdate = update
            _rkPlaceholder = placeholder
        }


        public var body: some View {
            let estado = _rkCaixa.obter()
            return GeometryReader { g in
                ZStack {
                    if _rkPronto {
                        Color.clear
                    } else {
                        _rkPlaceholder
                    }
                }
                .frame(width: g.size.width, height: g.size.height)
                .onAppear {
                    estado.tamanho = g.size
                    estado.quadroGlobal = g.frame(in: .global)
                }
                ._rksuiMedir(estado, g)
            }
            .contentShape(Rectangle())
            .gesture(DragGesture(minimumDistance: 1).onChanged { v in
                let c = _rkControles
                guard c != .none else { return }
                let dx = v.translation.width - _rkUltimoArrasto.width
                let dy = v.translation.height - _rkUltimoArrasto.height
                _rkUltimoArrasto = v.translation
                estado.arrastar(dx, dy, c)
            }.onEnded { _ in _rkUltimoArrasto = .zero })
            .task {
                guard !_rkPronto else { return }
                var conteudo = RealityViewCameraContent(_rkEstado: estado)
                await _rkMake(&conteudo)
                if _rkLayout != .flexible && !estado.centralizado {
                    let b = estado.raiz.visualBounds(recursive: true, relativeTo: nil)
                    if !b.isEmpty {
                        for f in estado.raiz.children { f.position -= b.center }
                    }
                    estado.centralizado = true
                }
                _rkUpdate?(&conteudo)
                _rkPronto = true
            }
            ._rksuiAtualizar(_rkPronto ? _rkUpdate : nil, estado)
        }
    }
}

extension View {
    /// mede o tamanho e o quadro global da vista a cada avaliação do GeometryReader
    internal func _rksuiMedir(_ e: _RKSUIEstado, _ g: GeometryProxy) -> some View {
        e.tamanho = g.size
        e.quadroGlobal = g.frame(in: .global)
        return self
    }

    /// chama update da RealityView a cada atualização da vista, depois de make
    @MainActor internal func _rksuiAtualizar(_ update: (@MainActor (inout RealityViewCameraContent) -> Void)?, _ e: _RKSUIEstado) -> some View {
        if let update {
            var c = RealityViewCameraContent(_rkEstado: e)
            update(&c)
        }
        return self
    }
}

// MARK: - RealityView

@MainActor @preconcurrency public struct RealityView<Content>: View where Content: View {
    public typealias DefaultPlaceholder = RealityViewDefaultPlaceholder
    internal let _rkConteudo: Content

    public var body: some View { _rkConteudo }
}

/// o placeholder padrão: área vazia enquanto make roda
@MainActor @preconcurrency public struct RealityViewDefaultPlaceholder: View {
    nonisolated internal init() {}
    public var body: some View { Color.clear }
}

extension RealityView {
    nonisolated public init<P>(make: @escaping @MainActor @Sendable (inout RealityViewCameraContent) async -> Void, update: (@MainActor (inout RealityViewCameraContent) -> Void)? = nil, @ViewBuilder placeholder: () -> P) where Content == RealityViewCameraContent.Body<P>, P: View {
        _rkConteudo = RealityViewCameraContent.Body(make: make, update: update, placeholder: placeholder())
    }

    nonisolated public init(make: @escaping @MainActor @Sendable (inout RealityViewCameraContent) async -> Void, update: (@MainActor (inout RealityViewCameraContent) -> Void)? = nil) where Content == RealityViewCameraContent.Body<RealityViewDefaultPlaceholder> {
        _rkConteudo = RealityViewCameraContent.Body(make: make, update: update, placeholder: RealityViewDefaultPlaceholder())
    }
}

extension RealityView: Sendable {}
extension RealityViewDefaultPlaceholder: Sendable {}
extension RealityViewCameraContent.Body: @unchecked Sendable {}

// MARK: - projeção entre o SwiftUI e a cena

public protocol RealityCoordinateSpaceProjecting {
    func project(point: SIMD3<Float>, to space: some CoordinateSpaceProtocol) -> CGPoint?
    func unproject(_ point: CGPoint, from space: some CoordinateSpaceProtocol, to realitySpace: some RealityCoordinateSpace, ontoPlane planeTransform: simd_float4x4) -> SIMD3<Float>?
    func ray(through point: CGPoint, in space: some CoordinateSpaceProtocol, to realitySpace: some RealityCoordinateSpace) -> (origin: SIMD3<Float>, direction: SIMD3<Float>)?
    func entity(at point: CGPoint, in space: some CoordinateSpaceProtocol) -> Entity?
    func entities(at point: CGPoint, in space: some CoordinateSpaceProtocol) -> [Entity]
    func hitTest(point: CGPoint, in space: some CoordinateSpaceProtocol, query: CollisionCastQueryType, mask: CollisionGroup) -> [CollisionCastHit]
}

/// as contas de projeção sobre o estado de uma RealityView, comuns ao conteúdo e aos valores de gesto
extension _RKSUIEstado {
    func pProject(_ point: SIMD3<Float>, _ space: some CoordinateSpaceProtocol) -> CGPoint? {
        MainActor.assumeIsolated { projetar(point) }.map { deLocal($0, space) }
    }

    func pRay(_ point: CGPoint, _ space: some CoordinateSpaceProtocol, _ rs: some RealityCoordinateSpace) -> (origin: SIMD3<Float>, direction: SIMD3<Float>)? {
        MainActor.assumeIsolated {
            guard let (o, d) = raio(paraLocal(point, space)) else { return nil }
            let inv = rs._resolve(in: contexto()).__cenaDoEspaco.inverse
            let o4 = inv * SIMD4<Float>(o, 1), d4 = inv * SIMD4<Float>(d, 0)
            return (SIMD3<Float>(o4.x, o4.y, o4.z), simd_normalize(SIMD3<Float>(d4.x, d4.y, d4.z)))
        }
    }

    func pUnproject(_ point: CGPoint, _ space: some CoordinateSpaceProtocol, _ rs: some RealityCoordinateSpace, _ plano: simd_float4x4) -> SIMD3<Float>? {
        MainActor.assumeIsolated {
            guard let (o, d) = raio(paraLocal(point, space)) else { return nil }
            let r = rs._resolve(in: contexto()).__cenaDoEspaco
            let p = r * plano
            var n = SIMD3<Float>(p.columns.1.x, p.columns.1.y, p.columns.1.z)
            guard simd_length(n) > 0 else { return nil }
            n = simd_normalize(n)
            let p0 = SIMD3<Float>(p.columns.3.x, p.columns.3.y, p.columns.3.z)
            let den = simd_dot(n, d)
            if Swift.abs(den) < 1e-9 { return nil }
            let t = simd_dot(n, p0 - o) / den
            if t <= 0 { return nil }
            let x = o + t * d
            let l = r.inverse * SIMD4<Float>(x, 1)
            return SIMD3<Float>(l.x, l.y, l.z)
        }
    }

    func pHitTest(_ point: CGPoint, _ space: some CoordinateSpaceProtocol, _ query: CollisionCastQueryType, _ mask: CollisionGroup) -> [CollisionCastHit] {
        MainActor.assumeIsolated { batidas(paraLocal(point, space), query, mask) }
    }

    func pEntities(_ point: CGPoint, _ space: some CoordinateSpaceProtocol) -> [Entity] {
        var vistas = Set<ObjectIdentifier>()
        var saida: [Entity] = []
        for h in pHitTest(point, space, .all, .all) where vistas.insert(ObjectIdentifier(h.entity)).inserted {
            saida.append(h.entity)
        }
        return saida
    }
}

extension RealityViewCameraContent: RealityCoordinateSpaceProjecting {
    public func project(point: SIMD3<Float>, to space: some CoordinateSpaceProtocol) -> CGPoint? {
        _rkEstado.pProject(point, space)
    }

    public func unproject(_ point: CGPoint, from space: some CoordinateSpaceProtocol, to realitySpace: some RealityCoordinateSpace, ontoPlane: simd_float4x4) -> SIMD3<Float>? {
        _rkEstado.pUnproject(point, space, realitySpace, ontoPlane)
    }

    public func ray(through: CGPoint, in space: some CoordinateSpaceProtocol, to realitySpace: some RealityCoordinateSpace) -> (origin: SIMD3<Float>, direction: SIMD3<Float>)? {
        _rkEstado.pRay(through, space, realitySpace)
    }

    public func entity(at point: CGPoint, in space: some CoordinateSpaceProtocol) -> Entity? {
        _rkEstado.pHitTest(point, space, .nearest, .all).first?.entity
    }

    public func entities(at point: CGPoint, in space: some CoordinateSpaceProtocol) -> [Entity] {
        _rkEstado.pEntities(point, space)
    }

    public func hitTest(point: CGPoint, in space: some CoordinateSpaceProtocol, query: CollisionCastQueryType = .all, mask: CollisionGroup = .all) -> [CollisionCastHit] {
        _rkEstado.pHitTest(point, space, query, mask)
    }
}
