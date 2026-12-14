// mOS — RealityFoundation, onda 7: eventos e o relógio do motor.
// Assinaturas copiadas do .swiftinterface do SDK (macOS 27.2); os tipos que nasceram no RealityKit levam
// @_originallyDefinedIn(module: "RealityKit", macOS 12.0) como lá. Compilar com -module-name RealityFoundation, junto com
// os arquivos da onda 6 e importando o módulo Combine (o Scene.Publisher é um Combine.Publisher e o subscribe devolve um
// Combine.Cancellable).
// Sem GPU nem motor de renderização, o "quadro" do RealityKit é um temporizador de 60 Hz na fila principal: ele só fica
// ligado enquanto há animação, áudio ou assinante de SceneEvents.Update, e cada tique avança as animações pelo relógio de
// parede e entrega o SceneEvents.Update às cenas que têm assinante. Os eventos de animação e de áudio saem quando os
// controladores mudam de estado; os de colisão, física e hierarquia existem como tipos e nunca são emitidos, porque não
// há simulação física (é o que acontece no macOS numa cena sem corpos dinâmicos).
import Foundation
import Darwin
import Dispatch
import simd
import Combine

// MARK: - Event

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public protocol Event: Sendable {}

// MARK: - SceneEvents

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum SceneEvents {
    public struct Update: Event {
        public let scene: Scene
        public let deltaTime: TimeInterval
    }

    public struct AnchoredStateChanged: Event {
        public let isAnchored: Bool
        public let anchor: any HasAnchoring
    }
}

@available(macOS 12.0, *)
extension SceneEvents {
    public struct DidAddEntity: Event {
        public let entity: Entity
    }

    public struct DidActivateEntity: Event {
        public let entity: Entity
    }

    public struct WillDeactivateEntity: Event {
        public let entity: Entity
    }

    public struct WillRemoveEntity: Event {
        public let entity: Entity
    }

    public struct DidReparentEntity: Event {
        public let child: Entity
        public let previousParent: Entity?
    }
}

// MARK: - AnimationEvents

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum AnimationEvents {
    public struct PlaybackCompleted: Event {
        public let playbackController: AnimationPlaybackController
    }

    public struct PlaybackLooped: Event {
        public let playbackController: AnimationPlaybackController
    }

    public struct PlaybackTerminated: Event {
        public let playbackController: AnimationPlaybackController
    }
}

@available(macOS 15.0, *)
extension AnimationEvents {
    public struct PlaybackStarted: Event {
        public let playbackController: AnimationPlaybackController
    }
}

@available(macOS 15.0, *)
extension AnimationEvents {
    public struct SkeletalPoseUpdateComplete: Event {
        public let deltaTime: Float
    }
}

@available(macOS 27.0, *)
extension AnimationEvents {
    public struct RootMotionDidUpdate: Event {
        public let entity: Entity
        public let rootMotionTransform: Transform
        public let deltaTime: TimeInterval
        internal let _suprimir: _RKCaixaBool

        public var suppressesAutomaticApplication: Bool {
            get { _suprimir.valor }
            nonmutating set { _suprimir.valor = newValue }
        }
    }
}

/// caixa de referência para as propriedades "nonmutating set" dos eventos
internal final class _RKCaixaBool: @unchecked Sendable {
    var valor: Bool
    init(_ valor: Bool) { self.valor = valor }
}

// MARK: - AudioEvents

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum AudioEvents {
    public struct PlaybackCompleted: Event {
        public var playbackController: AudioPlaybackController
    }
}

// MARK: - CollisionEvents

@available(macOS 15.0, *)
public struct Contact: Sendable {
    public let point: SIMD3<Float>
    public let normal: SIMD3<Float>
    public let impulse: Float
    public let impulseDirection: SIMD3<Float>
    public let penetrationDistance: Float
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
public enum CollisionEvents {
    public struct Began: Event {
        public let entityA: Entity
        public let entityB: Entity
        public let position: SIMD3<Float>
        public let impulse: Float
        internal let _penetracao: Float
        internal let _direcaoImpulso: SIMD3<Float>
        internal let _contatos: [Any]
    }

    public struct Updated: Event {
        public let entityA: Entity
        public let entityB: Entity
        public let position: SIMD3<Float>
        public let impulse: Float
        internal let _penetracao: Float
        internal let _direcaoImpulso: SIMD3<Float>
        internal let _contatos: [Any]
    }

    public struct Ended: Event {
        public let entityA: Entity
        public let entityB: Entity
    }
}

@available(macOS 15.0, *)
extension CollisionEvents.Began {
    public var penetrationDistance: Float { _penetracao }
    public var impulseDirection: SIMD3<Float> { _direcaoImpulso }
    public var contacts: [Contact] { _contatos.compactMap { $0 as? Contact } }
}

@available(macOS 15.0, *)
extension CollisionEvents.Updated {
    public var penetrationDistance: Float { _penetracao }
    public var impulseDirection: SIMD3<Float> { _direcaoImpulso }
    public var contacts: [Contact] { _contatos.compactMap { $0 as? Contact } }
}

// MARK: - ComponentEvents

@available(macOS 12.0, *)
public enum ComponentEvents {
    public struct DidAdd: Event {
        public let entity: Entity
        public let componentType: any Component.Type
    }

    public struct DidActivate: Event {
        public let entity: Entity
        public let componentType: any Component.Type
    }

    public struct WillDeactivate: Event {
        public let entity: Entity
        public let componentType: any Component.Type
    }

    public struct WillRemove: Event {
        public let entity: Entity
        public let componentType: any Component.Type
    }

    public struct DidChange: Event {
        public let entity: Entity
        public let componentType: any Component.Type
    }
}

// MARK: - PhysicsSimulationEvents

@available(macOS 15.0, *)
public enum PhysicsSimulationEvents {
    public struct WillSimulate: Event {
        public let deltaTime: TimeInterval
        @available(macOS, deprecated: 26.0, renamed: "simulationRootEntity")
        public let simulationEntity: Entity
        @available(macOS 26.0, *)
        public var simulationRootEntity: Entity? { _raiz }
        internal let _raiz: Entity?
    }

    public struct DidSimulate: Event {
        public let deltaTime: TimeInterval
        @available(macOS, deprecated: 26.0, renamed: "simulationRootEntity")
        public let simulationEntity: Entity
        @available(macOS 26.0, *)
        public var simulationRootEntity: Entity? { _raiz }
        internal let _raiz: Entity?
    }
}

// MARK: - Registro das assinaturas

/// uma assinatura de evento: o tipo do evento, a cena, a origem opcional (o id da entidade ou da cena) e o componente
internal final class _RKAssinatura: @unchecked Sendable {
    let id: UInt64
    let tipo: ObjectIdentifier
    let cenaID: UInt64
    weak var cena: Scene?
    let fonte: UInt64?
    /// a origem pedida não é entidade nem cena: nada a emite
    let fonteEstranha: Bool
    let componente: ObjectIdentifier?
    let entregar: (Any) -> Void

    init(tipo: ObjectIdentifier, cena: Scene, fonte: UInt64?, fonteEstranha: Bool, componente: ObjectIdentifier?,
         entregar: @escaping (Any) -> Void) {
        id = _rkNovoID()
        self.tipo = tipo
        cenaID = cena._rkID
        self.cena = cena
        self.fonte = fonte
        self.fonteEstranha = fonteEstranha
        self.componente = componente
        self.entregar = entregar
    }
}

internal let _rkTravaEventos = _RKTrava()
nonisolated(unsafe) internal var _rkAssinaturas: [_RKAssinatura] = []

/// o id de uma origem de evento: entidade ou cena; as outras origens não emitem nada
internal func _rkIDDaFonte(_ fonte: (any EventSource)?) -> (UInt64?, Bool) {
    guard let fonte else { return (nil, false) }
    if let e = fonte as? Entity { return (e._rkID, false) }
    if let c = fonte as? Scene { return (c._rkID, false) }
    return (nil, true)
}

internal func _rkRegistrar(_ a: _RKAssinatura) {
    _rkTravaEventos.com { _rkAssinaturas.append(a) }
    if a.tipo == ObjectIdentifier(SceneEvents.Update.self) {
        DispatchQueue.main.async { MainActor.assumeIsolated { _RKMotor.compartilhado.avaliarLigado() } }
    }
}

internal func _rkCancelar(_ id: UInt64) {
    _rkTravaEventos.com { _rkAssinaturas.removeAll { $0.id == id } }
}

/// entrega um evento às assinaturas da cena que pedem esse tipo, essa origem (ou nenhuma) e esse componente (ou nenhum)
@MainActor
internal func _rkEmitir<E: Event>(_ evento: E, cena: Scene?, fontes: [UInt64], componente: (any Component.Type)? = nil) {
    guard let cena else { return }
    // as assinaturas guardadas por storeWhileEntityActive caem antes de qualquer entrega se a entidade saiu de cena
    _rkPodarRetidos()
    let tipo = ObjectIdentifier(E.self)
    let comp = componente.map { ObjectIdentifier($0) }
    let alvo: [_RKAssinatura] = _rkTravaEventos.com {
        _rkAssinaturas.filter { a in
            guard a.tipo == tipo, a.cenaID == cena._rkID, !a.fonteEstranha else { return false }
            if let f = a.fonte, f != cena._rkID, !fontes.contains(f) { return false }
            if let c = a.componente, c != comp { return false }
            return true
        }
    }
    for a in alvo { a.entregar(evento) }
}

@MainActor
internal func _rkEmitir<E: Event>(_ evento: E, entidade: Entity?) {
    guard let entidade else { return }
    _rkEmitir(evento, cena: entidade.scene, fontes: [entidade._rkID])
}

/// as cenas vivas com assinante de SceneEvents.Update
internal func _rkCenasComUpdate() -> [Scene] {
    let tipo = ObjectIdentifier(SceneEvents.Update.self)
    return _rkTravaEventos.com {
        _rkAssinaturas.removeAll { $0.cena == nil }
        var vistas = Set<UInt64>()
        var cenas: [Scene] = []
        for a in _rkAssinaturas where a.tipo == tipo {
            if let c = a.cena, vistas.insert(a.cenaID).inserted { cenas.append(c) }
        }
        return cenas
    }
}

// MARK: - O relógio do motor

/// o relógio de parede do motor, em segundos
internal func _rkAgora() -> TimeInterval {
    TimeInterval(DispatchTime.now().uptimeNanoseconds) / 1_000_000_000
}

/// o relógio que o Entity.defaultAnimationClock devolve: o relógio do host, como o CMClockGetHostTimeClock()
internal final class _RKRelogioHost: @unchecked Sendable {
    static let compartilhado = _RKRelogioHost()
}

/// o "quadro" do motor: um temporizador de 60 Hz na fila principal, ligado só enquanto há trabalho
@MainActor
internal final class _RKMotor {
    static let compartilhado = _RKMotor()

    private var temporizador: DispatchSourceTimer?
    private var ultimo: TimeInterval = 0
    private var passos: [(id: UInt64, passo: (TimeInterval) -> Bool)] = []

    /// registra um passo chamado a cada quadro com o intervalo desde o anterior; o passo devolve false para sair
    @discardableResult
    func adicionar(_ passo: @escaping (TimeInterval) -> Bool) -> UInt64 {
        let id = _rkNovoID()
        passos.append((id, passo))
        avaliarLigado()
        return id
    }

    func remover(_ id: UInt64) {
        passos.removeAll { $0.id == id }
    }

    func avaliarLigado() {
        let precisa = !passos.isEmpty || !_rkCenasComUpdate().isEmpty
        if precisa, temporizador == nil {
            let t = DispatchSource.makeTimerSource(queue: .main)
            t.schedule(deadline: .now() + .milliseconds(16), repeating: .microseconds(16_667), leeway: .milliseconds(2))
            t.setEventHandler { MainActor.assumeIsolated { _RKMotor.compartilhado.tique() } }
            ultimo = _rkAgora()
            temporizador = t
            t.resume()
        } else if !precisa, let t = temporizador {
            t.cancel()
            temporizador = nil
        }
    }

    private func tique() {
        let agora = _rkAgora()
        let dt = max(0, agora - ultimo)
        ultimo = agora
        let atuais = passos
        var sair = Set<UInt64>()
        for p in atuais where !p.passo(dt) { sair.insert(p.id) }
        if !sair.isEmpty { passos.removeAll { sair.contains($0.id) } }
        for cena in _rkCenasComUpdate() {
            _rkEmitir(SceneEvents.Update(scene: cena, deltaTime: dt), cena: cena, fontes: [])
        }
        _rkPodarRetidos()
        avaliarLigado()
    }
}

// MARK: - Scene.subscribe / publisher

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene {
    public func subscribe<E>(to event: E.Type, on sourceObject: (any EventSource)? = nil, _ handler: @escaping (E) -> Void) -> any Cancellable where E: Event {
        _rkAssinar(event, on: sourceObject, componente: nil, handler)
    }

    public func publisher<E>(for event: E.Type, on sourceObject: (any EventSource)? = nil) -> Scene.Publisher<E> where E: Event {
        let (f, estranha) = _rkIDDaFonte(sourceObject)
        return Scene.Publisher<E>(_cena: self, _fonte: f, _fonteEstranha: estranha, _componente: nil)
    }

    internal func _rkAssinar<E: Event>(_ event: E.Type, on sourceObject: (any EventSource)?, componente: (any Component.Type)?,
                                       _ handler: @escaping (E) -> Void) -> any Cancellable {
        let (f, estranha) = _rkIDDaFonte(sourceObject)
        let a = _RKAssinatura(tipo: ObjectIdentifier(E.self), cena: self, fonte: f, fonteEstranha: estranha,
                              componente: componente.map { ObjectIdentifier($0) }) { valor in
            if let e = valor as? E { handler(e) }
        }
        _rkRegistrar(a)
        let id = a.id
        return AnyCancellable { _rkCancelar(id) }
    }
}

@available(macOS 10.15, *)
extension Scene {
    public func subscribe<E>(to event: E.Type, on sourceObject: (any EventSource)? = nil, componentType: (any Component.Type)?, _ handler: @escaping (E) -> Void) -> any Cancellable where E: Event {
        _rkAssinar(event, on: sourceObject, componente: componentType, handler)
    }

    public func publisher<E>(for event: E.Type, on sourceObject: (any EventSource)? = nil, componentType: (any Component.Type)?) -> Scene.Publisher<E> where E: Event {
        let (f, estranha) = _rkIDDaFonte(sourceObject)
        return Scene.Publisher<E>(_cena: self, _fonte: f, _fonteEstranha: estranha,
                                  _componente: componentType.map { ObjectIdentifier($0) })
    }
}

@available(macOS 10.15, *)
@_originallyDefinedIn(module: "RealityKit", macOS 12.0)
extension Scene {
    public struct Publisher<E>: Combine.Publisher where E: Event {
        public typealias Output = E
        public typealias Failure = Never

        internal let _cena: Scene
        internal let _fonte: UInt64?
        internal let _fonteEstranha: Bool
        internal let _componente: ObjectIdentifier?

        public func receive<S>(subscriber: S) where E == S.Input, S: Subscriber, S.Failure == Never {
            let s = _RKInscricaoCena<E, S>(subscriber)
            let a = _RKAssinatura(tipo: ObjectIdentifier(E.self), cena: _cena, fonte: _fonte, fonteEstranha: _fonteEstranha,
                                  componente: _componente) { [weak s] valor in
                if let e = valor as? E { s?.entregar(e) }
            }
            s.idAssinatura = a.id
            _rkRegistrar(a)
            subscriber.receive(subscription: s)
        }
    }
}

/// a inscrição de um assinante do Scene.Publisher: guarda a demanda pedida e entrega os eventos enquanto houver demanda
internal final class _RKInscricaoCena<E: Event, S: Subscriber>: Subscription, @unchecked Sendable where S.Input == E, S.Failure == Never {
    private var assinante: S?
    private var pendente: Subscribers.Demand = .none
    private let trava = _RKTrava()
    var idAssinatura: UInt64 = 0

    init(_ assinante: S) { self.assinante = assinante }

    func request(_ demand: Subscribers.Demand) {
        trava.com { pendente += demand }
    }

    func cancel() {
        trava.com { assinante = nil }
        _rkCancelar(idAssinatura)
    }

    func entregar(_ e: E) {
        let alvo: S? = trava.com {
            guard let a = assinante, pendente > 0 else { return nil }
            pendente -= 1
            return a
        }
        guard let alvo else { return }
        let mais = alvo.receive(e)
        trava.com { pendente += mais }
    }
}

// MARK: - EventSubscription

@available(macOS 15.0, *)
public struct EventSubscription {
    internal final class _Estado: @unchecked Sendable {
        let tipo: ObjectIdentifier
        let fonte: (any EventSource)?
        let componente: (any Component.Type)?
        let entregar: (Any) -> Void
        var ids: [UInt64] = []
        init(tipo: ObjectIdentifier, fonte: (any EventSource)?, componente: (any Component.Type)?, entregar: @escaping (Any) -> Void) {
            self.tipo = tipo
            self.fonte = fonte
            self.componente = componente
            self.entregar = entregar
        }
    }

    internal let _estado: _Estado

    internal init<E: Event>(_ tipo: E.Type, on fonte: (any EventSource)?, componentType: (any Component.Type)?,
                            _ handler: @escaping (E) -> Void) {
        _estado = _Estado(tipo: ObjectIdentifier(E.self), fonte: fonte, componente: componentType) { valor in
            if let e = valor as? E { handler(e) }
        }
    }

    public func cancel() {
        let ids = _estado.ids
        _estado.ids = []
        for id in ids { _rkCancelar(id) }
    }

    public func subscribe(to scene: Scene) {
        let (f, estranha) = _rkIDDaFonte(_estado.fonte)
        let a = _RKAssinatura(tipo: _estado.tipo, cena: scene, fonte: f, fonteEstranha: estranha,
                              componente: _estado.componente.map { ObjectIdentifier($0) }, entregar: _estado.entregar)
        _estado.ids.append(a.id)
        _rkRegistrar(a)
    }
}

// MARK: - Cancellable.storeWhileEntityActive

/// as assinaturas guardadas enquanto a entidade está ativa (na cena e habilitada); a poda roda antes de cada entrega
/// de evento e a cada quadro do motor, então nenhum handler é chamado depois que a entidade sai de cena
@MainActor internal var _rkRetidos: [(entidade: _RKFraca, itens: [any Cancellable])] = []

internal final class _RKFraca {
    weak var entidade: Entity?
    init(_ e: Entity) { entidade = e }
}

@MainActor
internal func _rkPodarRetidos() {
    var ficam: [(entidade: _RKFraca, itens: [any Cancellable])] = []
    for r in _rkRetidos {
        if let e = r.entidade.entidade, e.isActive {
            ficam.append(r)
        } else {
            for c in r.itens { c.cancel() }
        }
    }
    _rkRetidos = ficam
}

@available(macOS 10.15, *)
extension Cancellable {
    @MainActor public func storeWhileEntityActive(_ entity: Entity) {
        guard entity.isActive else {
            cancel()
            return
        }
        if let i = _rkRetidos.firstIndex(where: { $0.entidade.entidade === entity }) {
            _rkRetidos[i].itens.append(self)
        } else {
            _rkRetidos.append((_RKFraca(entity), [self]))
        }
    }
}
