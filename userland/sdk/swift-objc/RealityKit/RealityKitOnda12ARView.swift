// mOS — RealityKit, onda 12: o ARView do macOS (a vista NSView do RealityKit fora de uma sessão AR).
// A vista tem a sua Scene, o ambiente (fundo, luz baseada em imagem, reverberação), as opções de depuração e de
// estatística e a câmera: a primeira PerspectiveCamera ativa da cena ou, sem ela, a câmera virtual do ARView do macOS
// em (0, 0, 2) olhando para -z, com 60° de campo vertical (valores medidos no ARView do macOS 27.2). project, unproject,
// ray e hitTest fazem a mesma conta de câmera perspectiva, com a origem no canto inferior esquerdo (a vista não é
// invertida), e o hitTest usa o Scene.raycast do RealityFoundation. O clique sem arrasto vira __handleTapAtPoint, que
// avisa o __delegatePrivate. O laço de eventos da cena (SceneEvents.Update) mede o tempo de quadro e chama
// update(_:deltaTime:) do delegado.
// O mOS não tem o motor de renderização do RealityKit: nada é desenhado, renderCallbacks não é chamado e
// snapshot entrega nil, o que o ARView faz quando a captura do quadro falha.
// Assinaturas do .swiftinterface do SDK (macOS 27.2). Fica de fora: __services (o __ServiceLocator do motor) e
// makeBackingLayer (o CALayer do QuartzCore não está no módulo clang deste overlay).
@_spi(RealityKit) import RealityFoundation
import Foundation
import Darwin
import CoreGraphics
import Metal
import Combine
import simd

// MARK: - delegado privado

public protocol __ARViewDelegatePrivate: AnyObject {
    func viewWillProcessTapInteraction(_ view: ARView)
    func view(_ view: ARView, performedTapInteraction: Bool, for entity: Entity?)
    func view(_ view: ARView, performedProximityInteractionsForEntities: [Entity])
    func update(_ view: ARView, deltaTime: Float)
}

extension __ARViewDelegatePrivate {
    /// requisito opcional: o delegado que não trata a proximidade não faz nada com ela
    public func view(_ view: ARView, performedProximityInteractionsForEntities: [Entity]) {
        _ = (view, performedProximityInteractionsForEntities)
    }
}

public typealias ARViewBase = NSView

// MARK: - ARView

nonisolated(unsafe) internal var _rkProximoAlvo: UInt = 1

@objc @available(macOS 10.15, *)
@MainActor @preconcurrency open class ARView: ARViewBase {
    internal let _rkCena: Scene
    internal var _rkAmbiente: ARView.Environment
    internal var _rkDepuracao: ARView.DebugOptions = []
    internal var _rkEstatisticas: ARView.__StatisticsOptions = ARView.__StatisticsOptions(rawValue: 545)
    internal var _rkSemTextoEstatistica = false
    internal var _rkIntervaloPerfil: Float = 1
    internal var _rkEstatisticasProprias: [(String, Float)] = []
    internal var _rkAramado = false
    internal var _rkAudioLigado = false
    internal var _rkAlvo: UInt = 0
    internal var _rkTempoQuadro: Float = -1
    internal var _rkOrigemFisica: Entity?
    internal var _rkCallbacks = ARView.RenderCallbacks()
    internal var _rkUpdate: (any Cancellable)?
    internal var _rkArrastou = false
    internal var _rkIniciarGatilho = true

    public var scene: Scene { _rkCena }

    weak public var __delegatePrivate: (any __ARViewDelegatePrivate)?

    public var __automaticallyInvokesStartTrigger: Bool {
        get { _rkIniciarGatilho }
        set { _rkIniciarGatilho = newValue }
    }

    public var debugOptions: ARView.DebugOptions {
        get { _rkDepuracao }
        set { _rkDepuracao = newValue; needsDisplay = true }
    }

    public var environment: ARView.Environment {
        get { _rkAmbiente }
        set {
            _rkAmbiente = newValue
            _rkAplicarAmbiente()
            needsDisplay = true
        }
    }

    /// a pose da câmera que a vista usa, no espaço da cena
    public var cameraTransform: Transform { Transform(matrix: _rkCamera().matriz) }

    public var audioListener: Entity? {
        get { _rkCena.__audioListener }
        set { _rkCena.__audioListener = newValue }
    }

    /// a entidade que leva a luz do ambiente (ImageBasedLightComponent), fora das âncoras da cena
    public var __environmentEntity: Entity!
    public var __enableAutomaticFrameRate: Bool = true
    public var __preferredFrameRate: Float = 0

    @objc required override dynamic public init?(coder decoder: NSCoder) {
        _rkCena = Scene.__testInit(name: "ARView")
        _rkAmbiente = ARView.Environment._rkPadrao
        super.init(coder: decoder)
        _rkConfigurar()
    }

    @objc required override dynamic public init(frame frameRect: CGRect) {
        _rkCena = Scene.__testInit(name: "ARView")
        _rkAmbiente = ARView.Environment._rkPadrao
        super.init(frame: frameRect)
        _rkConfigurar()
    }

    internal func _rkConfigurar() {
        let e = Entity()
        e.name = "RealityKitEnvironment"
        __environmentEntity = e
        _rkAplicarAmbiente()
        _rkUpdate = _rkCena.subscribe(to: SceneEvents.Update.self) { [weak self] ev in
            guard let self else { return }
            let dt = Float(ev.deltaTime)
            self._rkTempoQuadro = dt
            self.__delegatePrivate?.update(self, deltaTime: dt)
        }
        __didInitializeEngine()
    }

    internal func _rkAplicarAmbiente() {
        guard let e = __environmentEntity else { return }
        let fonte: ImageBasedLightComponent.Source = _rkAmbiente.lighting.resource.map { .single($0) } ?? .none
        e.components.set(ImageBasedLightComponent(source: fonte, intensityExponent: _rkAmbiente.lighting.intensityExponent))
    }

    public func __setWireframeMode(displayWireframe: Bool) {
        _rkAramado = displayWireframe
        needsDisplay = true
    }

    public var __forceLocalizedProbes: Bool = false
    public var __parallaxBackgroundProbe: Bool = true

    /// o identificador do alvo de desenho: 0 até a vista entrar numa hierarquia de vistas
    public var __targetIdentifier: UInt { _rkAlvo }

    /// gancho para subclasses, chamado no fim da inicialização da vista
    open func __didInitializeEngine() {
        _rkAplicarAmbiente()
    }

    public var __disableComposition: Bool = false
    public var __nonARKitDevices: Bool = false

    @objc deinit {
        _rkUpdate?.cancel()
    }

    /// o toque do RealityKit: avisa o delegado e procura a entidade sob o ponto (coordenadas da vista)
    public func __handleTapAtPoint(point: CGPoint) {
        __delegatePrivate?.viewWillProcessTapInteraction(self)
        let alvo = entity(at: point)
        __delegatePrivate?.view(self, performedTapInteraction: alvo != nil, for: alvo)
    }

    public struct DebugOptions: OptionSet {
        public let rawValue: Int
        public static let none: ARView.DebugOptions = DebugOptions(rawValue: 0)
        public static let showPhysics: ARView.DebugOptions = DebugOptions(rawValue: 1 << 0)
        public static let showStatistics: ARView.DebugOptions = DebugOptions(rawValue: 1 << 1)
        public init(rawValue: Int) { self.rawValue = rawValue }
    }

    public var __statisticsOptions: ARView.__StatisticsOptions {
        get { _rkEstatisticas }
        set { _rkEstatisticas = newValue }
    }

    public func __frameProfilerAddCustomStatistic(_ statName: String, _ statValue: Float) {
        if let i = _rkEstatisticasProprias.firstIndex(where: { $0.0 == statName }) {
            _rkEstatisticasProprias[i].1 = statValue
        } else {
            _rkEstatisticasProprias.append((statName, statValue))
        }
    }

    public var __disableStatisticsRendering: Bool {
        get { _rkSemTextoEstatistica }
        set { _rkSemTextoEstatistica = newValue }
    }

    /// o texto de uma estatística, com o que a vista mede: tempo de quadro, entidades, malhas e as estatísticas
    /// próprias; as do motor de renderização (memória da GPU, térmica, Metal) não têm fonte no mOS e saem vazias
    public func __getStatisticsStringForSingleOption(statisticOption: ARView.__StatisticsOptions) -> String {
        var linhas: [String] = []
        if statisticOption.contains(.frameTimeStatistics) {
            if _rkTempoQuadro >= 0 {
                linhas.append(String(format: "Frame Time: %.2f ms (%.1f fps)", Double(_rkTempoQuadro * 1000),
                                     _rkTempoQuadro > 0 ? Double(1 / _rkTempoQuadro) : 0))
            } else {
                linhas.append("Frame Time: -")
            }
        }
        let todas = _rkTodasEntidades()
        if statisticOption.contains(.ecsStatistics) {
            linhas.append("Entities: \(todas.count)")
        }
        if statisticOption.contains(.meshStatistics) {
            var modelos = 0, partes = 0
            for e in todas {
                if let m = e.components[ModelComponent.self] {
                    modelos += 1
                    for md in m.mesh.contents.models { partes += md.parts.count }
                }
            }
            linhas.append("Meshes: \(modelos)  Parts: \(partes)")
        }
        if statisticOption.contains(.physicsStatistics) {
            linhas.append("Colliders: \(todas.filter { $0.components.has(CollisionComponent.self) }.count)")
        }
        if statisticOption.contains(.customStatistics) {
            for (n, v) in _rkEstatisticasProprias { linhas.append("\(n): \(v)") }
        }
        return linhas.joined(separator: "\n")
    }

    public struct __StatisticsOptions: OptionSet {
        public let rawValue: UInt32
        public static let frameTimeStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 0)
        public static let animationStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 1)
        public static let assetPipelineStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 2)
        public static let audioStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 3)
        public static let ecsStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 4)
        public static let meshStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 5)
        public static let networkStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 6)
        public static let physicsStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 7)
        public static let renderingStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 8)
        public static let memoryStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 9)
        public static let thermalStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 10)
        public static let sceneUnderstandingStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 11)
        public static let mtlCounterAPIStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 12)
        public static let customStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 13)
        public static let attributionStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 14)
        public static let caStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 15)
        public static let cgStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 16)
        public static let vfxStatistics: ARView.__StatisticsOptions = __StatisticsOptions(rawValue: 1 << 17)
        public init(rawValue: UInt32) { self.rawValue = rawValue }
    }

    public func __setProfilerUpdateInterval(newInterval: Float) {
        _rkIntervaloPerfil = Swift.max(0, newInterval)
    }

    /// o último intervalo entre quadros do laço da cena, em segundos; -1 antes do primeiro quadro
    public func __frameTime() -> Float { _rkTempoQuadro }

    public typealias Image = NSImage

    /// sem o motor de renderização não há quadro para capturar: a conclusão recebe nil, como numa captura que falha
    public func snapshot(saveToHDR: Bool, completion: @escaping (_ image: ARView.Image?) -> Void) {
        _ = saveToHDR
        DispatchQueue.main.async { completion(nil) }
    }

    public func __startAudioEngine() { _rkAudioLigado = true }
    public func __stopAudioEngine() { _rkAudioLigado = false }

    /// distância, em metros, da câmera à origem da entidade
    public func __distanceInMetersFromEntity(_ entity: Entity) -> Float {
        let p = entity.position(relativeTo: nil)
        return simd_length(p - _rkCamera().posicao)
    }

    // MARK: câmera

    internal struct _RKCamera {
        var matriz: simd_float4x4
        var tanMeioV: Float
        var perto: Float
        var longe: Float
        var posicao: SIMD3<Float> { SIMD3<Float>(matriz.columns.3.x, matriz.columns.3.y, matriz.columns.3.z) }
    }

    internal func _rkTodasEntidades() -> [Entity] {
        var saida: [Entity] = []
        func visitar(_ e: Entity) {
            saida.append(e)
            for f in e.children { visitar(f) }
        }
        for a in _rkCena.anchors {
            if let e = a as? Entity { visitar(e) }
        }
        return saida
    }

    internal var _rkAspecto: Float {
        let s = bounds.size
        return s.height > 0 ? Float(s.width / s.height) : 1
    }

    internal func _rkCamera() -> _RKCamera {
        for e in _rkTodasEntidades() where e.isActive {
            if let c = e.components[PerspectiveCameraComponent.self] {
                var tv = tanf(c.fieldOfViewInDegrees * .pi / 360)
                if c.fieldOfViewOrientation == .horizontal { tv /= _rkAspecto }
                return _RKCamera(matriz: e.transformMatrix(relativeTo: nil), tanMeioV: tv, perto: c.near, longe: c.far)
            }
        }
        var m = matrix_identity_float4x4
        m.columns.3 = SIMD4<Float>(0, 0, 2, 1)
        return _RKCamera(matriz: m, tanMeioV: tanf(Float.pi / 6), perto: 0.01, longe: .infinity)
    }

    /// direção, no espaço da câmera, do raio que passa por um ponto normalizado (-1...1) da vista
    internal func _rkDirecaoCamera(_ nx: Float, _ ny: Float, _ cam: _RKCamera, aspecto: Float) -> SIMD3<Float> {
        simd_normalize(SIMD3<Float>(nx * cam.tanMeioV * aspecto, ny * cam.tanMeioV, -1))
    }
}

@available(macOS 10.15, *)
extension ARView {
    public struct Environment {
        public typealias Color = NSColor

        public struct Background {
            internal enum _Valor {
                case cor(NSColor)
                case ceu(EnvironmentResource)
            }
            internal let _rkValor: _Valor

            public static func skybox(_ resource: EnvironmentResource) -> ARView.Environment.Background {
                Background(_rkValor: .ceu(resource))
            }

            public static func color(_ color: ARView.Environment.Color) -> ARView.Environment.Background {
                Background(_rkValor: .cor(color))
            }
        }

        public struct ImageBasedLight {
            public var resource: EnvironmentResource?
            public var intensityExponent: Float
        }

        public enum Reverb {
            public enum Preset {
                case smallRoom
                case mediumRoom
                case largeRoom
                case mediumHall
                case largeHall
                case cathedral
            }

            case noReverb
            case preset(ARView.Environment.Reverb.Preset)

            /// a reverberação que o RealityKit escolhe sozinho: a da sala pequena
            public static var automatic: ARView.Environment.Reverb { .preset(.smallRoom) }
        }

        public var background: ARView.Environment.Background
        public var lighting: ARView.Environment.ImageBasedLight
        public var reverb: ARView.Environment.Reverb

        public init(background: ARView.Environment.Background, lighting: ARView.Environment.ImageBasedLight, reverb: ARView.Environment.Reverb) {
            self.background = background
            self.lighting = lighting
            self.reverb = reverb
        }

        /// o ambiente de uma vista nova: fundo branco, sem luz de imagem, sem reverberação
        internal static var _rkPadrao: ARView.Environment {
            ARView.Environment(background: .color(NSColor(srgbRed: 1, green: 1, blue: 1, alpha: 1)),
                               lighting: ImageBasedLight(resource: nil, intensityExponent: 0), reverb: .noReverb)
        }
    }
}

@available(macOS 10.15, *)
extension ARView.Environment.Reverb: Equatable, Hashable {
    public static func == (a: ARView.Environment.Reverb, b: ARView.Environment.Reverb) -> Bool {
        switch (a, b) {
        case (.noReverb, .noReverb): return true
        case let (.preset(x), .preset(y)): return x == y
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .noReverb: hasher.combine(0)
        case .preset(let p): hasher.combine(1); hasher.combine(p)
        }
    }
}

@available(macOS 10.15, *)
extension ARView.Environment.Reverb.Preset: CaseIterable {}

@available(macOS 10.15, *)
extension ARView.Environment.Reverb.Preset: Equatable {}

@available(macOS 10.15, *)
extension ARView.Environment.Reverb.Preset: Hashable {}

// MARK: - eventos da vista

@available(macOS 10.15, *)
extension ARView {
    @objc override dynamic open func layout() {
        super.layout()
        needsDisplay = true
    }

    /// a escala da tela mudou (o NSView do mOS não tem implementação base a chamar)
    @objc override dynamic open func viewDidChangeBackingProperties() {
        needsDisplay = true
    }

    /// a vista entrou ou saiu de uma hierarquia: ganha um alvo de desenho ao entrar
    @objc override dynamic open func viewDidMoveToSuperview() {
        if superview != nil {
            if _rkAlvo == 0 {
                _rkAlvo = _rkProximoAlvo
                _rkProximoAlvo &+= 1
            }
        } else {
            _rkAlvo = 0
        }
    }

    @objc override dynamic open var frame: CGRect {
        @objc get { super.frame }
        @objc set {
            super.frame = newValue
            needsDisplay = true
        }
    }

    @objc override dynamic open func mouseDown(with event: NSEvent) { _rkArrastou = false }
    @objc override dynamic open func rightMouseDown(with event: NSEvent) { _rkArrastou = false }
    @objc override dynamic open func otherMouseDown(with event: NSEvent) { _rkArrastou = false }

    /// clique sem arrasto: o toque do RealityKit no ponto
    @objc override dynamic open func mouseUp(with event: NSEvent) {
        if !_rkArrastou { __handleTapAtPoint(point: convert(event.locationInWindow, from: nil)) }
        _rkArrastou = false
    }

    @objc override dynamic open func rightMouseUp(with event: NSEvent) { _rkArrastou = false }
    @objc override dynamic open func otherMouseUp(with event: NSEvent) { _rkArrastou = false }
    @objc override dynamic open func mouseDragged(with event: NSEvent) { _rkArrastou = true }
    @objc override dynamic open func rightMouseDragged(with event: NSEvent) { _rkArrastou = true }
    @objc override dynamic open func otherMouseDragged(with event: NSEvent) { _rkArrastou = true }

    /// o RealityKit acompanha o ponteiro para as interações de proximidade: as entidades sob ele vão ao delegado
    @objc override dynamic open func mouseMoved(with event: NSEvent) {
        guard let d = __delegatePrivate else { return }
        let sob = entities(at: convert(event.locationInWindow, from: nil))
        if !sob.isEmpty { d.view(self, performedProximityInteractionsForEntities: sob) }
    }

    @objc override dynamic open func scrollWheel(with event: NSEvent) { super.scrollWheel(with: event) }

    @objc override dynamic open var acceptsFirstResponder: Bool {
        @objc get { true }
    }

    @objc override dynamic open func keyDown(with event: NSEvent) { super.keyDown(with: event) }
    @objc override dynamic open func keyUp(with event: NSEvent) { super.keyUp(with: event) }
}

@available(macOS 10.15, *)
extension ARView {
    /// a entidade que serve de origem à simulação física (nil: a cena)
    public var physicsOrigin: Entity? {
        get { _rkOrigemFisica }
        set { _rkOrigemFisica = newValue }
    }
}

// MARK: - projeção e consultas

@available(macOS 10.15, *)
extension ARView {
    /// o ponto da vista (origem no canto inferior esquerdo) onde um ponto da cena aparece
    public func project(_ point: SIMD3<Float>) -> CGPoint? {
        let s = bounds.size
        guard s.width > 0, s.height > 0 else { return nil }
        let cam = _rkCamera()
        let pc4 = cam.matriz.inverse * SIMD4<Float>(point.x, point.y, point.z, 1)
        let z = -pc4.z
        if Swift.abs(z) < 1e-9 { return nil }
        let nx = (pc4.x / z) / (cam.tanMeioV * _rkAspecto)
        let ny = (pc4.y / z) / cam.tanMeioV
        return CGPoint(x: CGFloat((nx + 1) * 0.5) * s.width, y: CGFloat((ny + 1) * 0.5) * s.height)
    }

    /// o ponto do plano de recorte próximo, no espaço da câmera, que corresponde a um ponto do viewport
    public func unproject(_ point: CGPoint, viewport: CGRect) -> SIMD3<Float>? {
        guard viewport.width > 0, viewport.height > 0 else { return nil }
        let cam = _rkCamera()
        let nx = Float((point.x - viewport.minX) / viewport.width) * 2 - 1
        let ny = Float((point.y - viewport.minY) / viewport.height) * 2 - 1
        let aspecto = Float(viewport.width / viewport.height)
        return SIMD3<Float>(nx * cam.tanMeioV * aspecto * cam.perto, ny * cam.tanMeioV * cam.perto, -cam.perto)
    }

    /// onde o raio do ponto cruza o plano XZ de planeTransform (no espaço da cena), à frente da câmera
    public func unproject(_ point: CGPoint, ontoPlane planeTransform: simd_float4x4) -> SIMD3<Float>? {
        unproject(point, ontoPlane: planeTransform, relativeToCamera: false)
    }

    public func unproject(_ point: CGPoint, ontoPlane planeTransform: simd_float4x4, relativeToCamera: Bool) -> SIMD3<Float>? {
        guard let r = ray(through: point) else { return nil }
        let plano = relativeToCamera ? _rkCamera().matriz * planeTransform : planeTransform
        var n = SIMD3<Float>(plano.columns.1.x, plano.columns.1.y, plano.columns.1.z)
        guard simd_length(n) > 0 else { return nil }
        n = simd_normalize(n)
        let p0 = SIMD3<Float>(plano.columns.3.x, plano.columns.3.y, plano.columns.3.z)
        let den = simd_dot(n, r.direction)
        if Swift.abs(den) < 1e-9 { return nil }
        let t = simd_dot(n, p0 - r.origin) / den
        if t <= 0 { return nil }
        return r.origin + t * r.direction
    }

    /// o raio da câmera que passa por um ponto da vista, no espaço da cena
    public func ray(through screenPoint: CGPoint) -> (origin: SIMD3<Float>, direction: SIMD3<Float>)? {
        let s = bounds.size
        guard s.width > 0, s.height > 0 else { return nil }
        let cam = _rkCamera()
        let nx = Float(screenPoint.x / s.width) * 2 - 1
        let ny = Float(screenPoint.y / s.height) * 2 - 1
        let dc = _rkDirecaoCamera(nx, ny, cam, aspecto: _rkAspecto)
        let r = cam.matriz * SIMD4<Float>(dc.x, dc.y, dc.z, 0)
        return (cam.posicao, simd_normalize(SIMD3<Float>(r.x, r.y, r.z)))
    }

    public func hitTest(_ point: CGPoint, query: CollisionCastQueryType = .all, mask: CollisionGroup = .all) -> [CollisionCastHit] {
        guard let r = ray(through: point) else { return [] }
        let cam = _rkCamera()
        let alcance: Float = cam.longe.isFinite ? cam.longe : 1000
        return _rkCena.raycast(origin: r.origin, direction: r.direction, length: alcance, query: query, mask: mask, relativeTo: nil)
    }

    public func entity(at point: CGPoint) -> Entity? {
        hitTest(point, query: .nearest).first?.entity
    }

    public func entities(at point: CGPoint) -> [Entity] {
        var vistas = Set<ObjectIdentifier>()
        var saida: [Entity] = []
        for h in hitTest(point, query: .all) where vistas.insert(ObjectIdentifier(h.entity)).inserted {
            saida.append(h.entity)
        }
        return saida
    }
}

// MARK: - callbacks de renderização

@available(macOS 12.0, *)
extension ARView {
    public struct PostProcessContext {
        public init(_ device: any MTLDevice, _ commandBuffer: any MTLCommandBuffer, _ sourceColorTexture: any MTLTexture, _ sourceDepthTexture: any MTLTexture, _ targetColorTexture: any MTLTexture, _ projection: simd_float4x4, _ time: TimeInterval) {
            self.device = device
            self.commandBuffer = commandBuffer
            self.sourceColorTexture = sourceColorTexture
            self.sourceDepthTexture = sourceDepthTexture
            self.targetColorTexture = targetColorTexture
            self.projection = projection
            self.time = time
        }

        public var device: any MTLDevice
        public var commandBuffer: any MTLCommandBuffer
        public var sourceColorTexture: any MTLTexture
        public var sourceDepthTexture: any MTLTexture
        public var targetColorTexture: any MTLTexture
        public var projection: simd_float4x4
        public var time: TimeInterval
    }

    public struct RenderCallbacks {
        public var prepareWithDevice: ((any MTLDevice) -> Void)?
        public var postProcess: ((ARView.PostProcessContext) -> Void)?
        public init() {
            prepareWithDevice = nil
            postProcess = nil
        }
    }

    /// guardados para o motor de renderização, que o mOS não tem: nenhum dos dois é chamado
    public var renderCallbacks: ARView.RenderCallbacks {
        get { _rkCallbacks }
        set { _rkCallbacks = newValue }
    }
}

// MARK: - Entity e a vista

@available(macOS 10.15, *)
extension Entity {
    /// o retângulo da vista que contém os limites visuais da entidade (a união das projeções dos oito cantos)
    public func __calculateScreenBoundingRect(in arView: ARView) -> CGRect {
        let b = visualBounds(recursive: true, relativeTo: nil)
        if b.isEmpty { return .null }
        var r = CGRect.null
        for x in [b.min.x, b.max.x] {
            for y in [b.min.y, b.max.y] {
                for z in [b.min.z, b.max.z] {
                    if let p = arView.project(SIMD3<Float>(x, y, z)) {
                        r = r.union(CGRect(origin: p, size: .zero))
                    }
                }
            }
        }
        return r
    }
}
