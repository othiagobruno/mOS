// mOS — RealityFoundation, onda 9: ações de entidade (macOS 15). EntityAction, os eventos e os manipuladores de ação,
// ActionAnimation e AnimationResource.makeActionAnimation, e as ações prontas (girar, orbitar, de/para/por, ênfase,
// billboard, ligar/desligar, impulso, tocar animação e tocar áudio). Assinaturas do .swiftinterface do SDK; os valores
// padrão, o tipo animado de cada ação e o formato Codable foram conferidos no RealityKit do macOS. A ação roda pelo motor
// de animação do overlay (onda 7): cada evento da ActionAnimation avança a ação no seu intervalo e emite started,
// updated e ended para os assinantes e para os manipuladores registrados.
import Foundation
import simd

// MARK: - tipos de evento e resolução de entidade

public struct ActionEventType: OptionSet, Hashable {
    public static var started: ActionEventType { ActionEventType(rawValue: 1 << 0) }
    public static var updated: ActionEventType { ActionEventType(rawValue: 1 << 1) }
    public static var ended: ActionEventType { ActionEventType(rawValue: 1 << 2) }
    public static var skipped: ActionEventType { ActionEventType(rawValue: 1 << 3) }
    public static var paused: ActionEventType { ActionEventType(rawValue: 1 << 4) }
    public static var resumed: ActionEventType { ActionEventType(rawValue: 1 << 5) }
    public static var terminated: ActionEventType { ActionEventType(rawValue: 1 << 6) }
    public init(rawValue: UInt) { self.rawValue = rawValue }
    public let rawValue: UInt
    public typealias ArrayLiteralElement = ActionEventType
    public typealias Element = ActionEventType
    public typealias RawValue = UInt
}

public enum ActionEntityResolution: Codable, Equatable {
    case entityPath(BindTarget.EntityPath)
    case entityNamed(String)

    /// a entidade que roda a ação: o caminho vazio
    public static var sourceEntity: ActionEntityResolution { .entityPath(BindTarget.EntityPath(_partes: [])) }

    public static func == (lhs: ActionEntityResolution, rhs: ActionEntityResolution) -> Bool {
        switch (lhs, rhs) {
        case (.entityPath(let a), .entityPath(let b)): return a._partes == b._partes
        case (.entityNamed(let a), .entityNamed(let b)): return a == b
        default: return false
        }
    }

    /// o formato do RealityKit: [0, caminho] ou [1, nome]
    public init(from decoder: any Decoder) throws {
        var c = try decoder.unkeyedContainer()
        let tipo = try c.decode(Int.self)
        let texto = try c.decode(String.self)
        switch tipo {
        case 0: self = .entityPath(BindTarget.EntityPath(_partes: _rkPartesDoCaminho(texto)))
        case 1: self = .entityNamed(texto)
        default: throw DecodingError.dataCorruptedError(in: c, debugDescription: "ActionEntityResolution: tipo \(tipo) desconhecido")
        }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.unkeyedContainer()
        switch self {
        case .entityPath(let p):
            try c.encode(0)
            try c.encode(_rkTextoDoCaminho(p._partes))
        case .entityNamed(let n):
            try c.encode(1)
            try c.encode(n)
        }
    }
}

/// o caminho de entidades como texto: os nomes separados por "/", com "cena:" e "ancora:" nos prefixos
internal func _rkTextoDoCaminho(_ partes: [BindPath.Part]) -> String {
    partes.compactMap { p -> String? in
        switch p {
        case .scene(let n): return "cena:" + n
        case .anchorEntity(let n): return "ancora:" + n
        case .entity(let n): return n
        default: return nil
        }
    }.joined(separator: "/")
}

internal func _rkPartesDoCaminho(_ texto: String) -> [BindPath.Part] {
    guard !texto.isEmpty else { return [] }
    return texto.split(separator: "/", omittingEmptySubsequences: true).map { s -> BindPath.Part in
        let n = String(s)
        if n.hasPrefix("cena:") { return .scene(String(n.dropFirst(5))) }
        if n.hasPrefix("ancora:") { return .anchorEntity(String(n.dropFirst(7))) }
        return .entity(n)
    }
}

@MainActor
internal func _rkResolverAcao(_ r: ActionEntityResolution, origem: Entity) -> Entity? {
    switch r {
    case .entityPath(let p):
        return p._partes.isEmpty ? origem : _rkResolverEntidade(p._partes, em: origem)
    case .entityNamed(let n):
        let raiz = origem._rkRaiz
        return raiz.name == n ? raiz : raiz.findEntity(named: n)
    }
}

// MARK: - EntityAction

public protocol EntityAction {
    associatedtype EventParameterType = Never
    var isReversible: Bool { get }
    var isAdditive: Bool { get }
    var animatedValueType: (any AnimatableData.Type)? { get }
}

internal let _rkTravaAcoes = _RKTrava()
/// os tipos de ação registrados e, para os Codable, como decodificar cada um pelo nome do tipo
nonisolated(unsafe) internal var _rkAcoesRegistradas: Set<ObjectIdentifier> = []
nonisolated(unsafe) internal var _rkDecodificadoresAcao: [String: (any Decoder) throws -> any EntityAction] = [:]
/// os criadores de manipulador por tipo de ação
nonisolated(unsafe) internal var _rkCriadoresManipulador: [ObjectIdentifier: (Any) -> (any ActionHandlerProtocol)?] = [:]
/// os assinantes por tipo de ação e por bit de ActionEventType
@MainActor internal var _rkAssinantesAcao: [ObjectIdentifier: [UInt: @MainActor (Any) -> Void]] = [:]

@MainActor
internal func _rkAssinar<A: EntityAction>(_ tipo: A.Type, _ eventos: ActionEventType, _ handler: @escaping @MainActor (ActionEvent<A>) -> Void) {
    var tabela = _rkAssinantesAcao[ObjectIdentifier(tipo)] ?? [:]
    for bit in 0..<7 where eventos.rawValue & (1 << UInt(bit)) != 0 {
        tabela[1 << UInt(bit)] = { if let e = $0 as? ActionEvent<A> { handler(e) } }
    }
    _rkAssinantesAcao[ObjectIdentifier(tipo)] = tabela
}

extension EntityAction {
    public var isReversible: Bool { true }
    public var isAdditive: Bool { false }

    public static func registerAction() {
        _ = _rkTravaAcoes.com { _rkAcoesRegistradas.insert(ObjectIdentifier(Self.self)) }
    }

    @preconcurrency @MainActor public static func subscribe(to eventType: ActionEventType, _ handler: @escaping @MainActor (ActionEvent<Self>) -> Void) {
        registerAction()
        _rkAssinar(Self.self, eventType, handler)
    }

    @preconcurrency @MainActor public static func unsubscribe(from eventType: ActionEventType) {
        guard var tabela = _rkAssinantesAcao[ObjectIdentifier(Self.self)] else { return }
        for bit in 0..<7 where eventType.rawValue & (1 << UInt(bit)) != 0 { tabela[1 << UInt(bit)] = nil }
        _rkAssinantesAcao[ObjectIdentifier(Self.self)] = tabela.isEmpty ? nil : tabela
    }

    @preconcurrency @MainActor public static func unsubscribeAll() {
        _rkAssinantesAcao[ObjectIdentifier(Self.self)] = nil
    }
}

extension EntityAction where Self: Decodable, Self: Encodable, Self.EventParameterType: Decodable, Self.EventParameterType: Encodable {
    /// registra também o decodificador, para a ação voltar de um arquivo pelo nome do tipo
    public static func registerAction() {
        _rkTravaAcoes.com {
            _rkAcoesRegistradas.insert(ObjectIdentifier(Self.self))
            _rkDecodificadoresAcao[String(reflecting: Self.self)] = { try Self(from: $0) }
        }
    }

    @preconcurrency @MainActor public static func subscribe(to eventType: ActionEventType, _ handler: @escaping @MainActor (ActionEvent<Self>) -> Void) {
        registerAction()
        _rkAssinar(Self.self, eventType, handler)
    }
}

// MARK: - ActionEvent

public struct ActionEvent<ActionType> where ActionType: EntityAction {
    public let playbackController: AnimationPlaybackController
    public let action: ActionType
    public let parameter: ActionType.EventParameterType?
    /// o estado da máquina de animação que roda a ação; nil quando ela roda direto numa reprodução
    internal let _rkEstado: (any AnimationStateProtocol)?
    public var animationState: (any AnimationStateProtocol)? { _rkEstado }
    public let targetEntity: Entity?
    public let reversed: Bool
    public let startTime: TimeInterval
    public let duration: TimeInterval

    internal init(_controlador: AnimationPlaybackController, acao: ActionType, parametro: ActionType.EventParameterType?, alvo: Entity?, invertido: Bool, inicio: TimeInterval, duracao: TimeInterval) {
        playbackController = _controlador
        action = acao
        parameter = parametro
        _rkEstado = nil
        targetEntity = alvo
        reversed = invertido
        startTime = inicio
        duration = duracao
    }
}

// MARK: - ActionHandlerProtocol

public protocol ActionHandlerProtocol {
    associatedtype ActionType: EntityAction
    typealias EventType = ActionEvent<Self.ActionType>
    mutating func actionStarted(event: Self.EventType)
    mutating func actionUpdated(event: Self.EventType)
    mutating func actionEnded(event: Self.EventType)
    mutating func actionSkipped(event: Self.EventType)
    mutating func actionPaused(event: Self.EventType)
    mutating func actionResumed(event: Self.EventType)
    mutating func actionTerminated(event: Self.EventType)
    static func register(_ creationHandler: @escaping (Self.EventType) -> (any ActionHandlerProtocol)?)
}

// os retornos são opcionais: o manipulador implementa só os que quer, e o padrão não faz nada (como no RealityKit)
extension ActionHandlerProtocol {
    public mutating func actionStarted(event: Self.EventType) {}
    public mutating func actionUpdated(event: Self.EventType) {}
    public mutating func actionEnded(event: Self.EventType) {}
    public mutating func actionSkipped(event: Self.EventType) {}
    public mutating func actionPaused(event: Self.EventType) {}
    public mutating func actionResumed(event: Self.EventType) {}
    public mutating func actionTerminated(event: Self.EventType) {}

    public static func register(_ creationHandler: @escaping (Self.EventType) -> (any ActionHandlerProtocol)?) {
        ActionType.registerAction()
        _rkTravaAcoes.com {
            _rkCriadoresManipulador[ObjectIdentifier(ActionType.self)] = { ev in (ev as? Self.EventType).flatMap(creationHandler) }
        }
    }
}

extension ActionHandlerProtocol where Self.ActionType: Decodable, Self.ActionType: Encodable, Self.ActionType.EventParameterType: Decodable, Self.ActionType.EventParameterType: Encodable {
    public static func register(_ creationHandler: @escaping (Self.EventType) -> (any ActionHandlerProtocol)?) {
        ActionType.registerAction()
        _rkTravaAcoes.com {
            _rkCriadoresManipulador[ObjectIdentifier(ActionType.self)] = { ev in (ev as? Self.EventType).flatMap(creationHandler) }
        }
    }
}

/// entrega o evento ao manipulador pelo tipo concreto dele
internal func _rkDespachar<H: ActionHandlerProtocol>(_ h: inout H, _ evento: Any, _ tipo: ActionEventType) {
    guard let e = evento as? H.EventType else { return }
    switch tipo.rawValue {
    case ActionEventType.started.rawValue: h.actionStarted(event: e)
    case ActionEventType.updated.rawValue: h.actionUpdated(event: e)
    case ActionEventType.ended.rawValue: h.actionEnded(event: e)
    case ActionEventType.skipped.rawValue: h.actionSkipped(event: e)
    case ActionEventType.paused.rawValue: h.actionPaused(event: e)
    case ActionEventType.resumed.rawValue: h.actionResumed(event: e)
    default: h.actionTerminated(event: e)
    }
}

// MARK: - ActionEventDefinition e ActionAnimation

public struct ActionEventDefinition<ActionType> where ActionType: EntityAction {
    public typealias EventParameterType = ActionType.EventParameterType
    public init(startTime: TimeInterval, duration: TimeInterval, parameter: ActionEventDefinition<ActionType>.EventParameterType? = nil) {
        self.startTime = startTime
        self.duration = duration
        self.parameter = parameter
    }
    public var startTime: TimeInterval
    public var duration: TimeInterval
    public var parameter: ActionEventDefinition<ActionType>.EventParameterType?
}

public struct ActionAnimation<ActionType>: AnimationDefinition where ActionType: EntityAction {
    public typealias EventDefinitionType = ActionEventDefinition<ActionType>
    public typealias EventParameterType = ActionType.EventParameterType

    public var name: String
    public var blendLayer: Int32
    public var bindTarget: BindTarget
    public var fillMode: AnimationFillMode
    public var trimStart: TimeInterval?
    public var trimEnd: TimeInterval?
    public var trimDuration: TimeInterval?
    public var offset: TimeInterval
    public var delay: TimeInterval
    public var speed: Float
    public var repeatMode: AnimationRepeatMode

    /// o fim do último evento
    public var duration: TimeInterval {
        eventDefinitions.reduce(0) { Swift.max($0, $1.startTime + Swift.max(0, $1.duration)) }
    }

    public init(for action: ActionType, events: [ActionAnimation<ActionType>.EventDefinitionType], name: String = "", bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) {
        self.action = action
        eventDefinitions = events
        self.name = name
        // sem alvo, a ação age na própria entidade (o caminho interno vazio, como no RealityKit)
        self.bindTarget = bindTarget ?? .internal(InternalBindPath(_chave: ""))
        self.blendLayer = blendLayer
        self.repeatMode = repeatMode
        self.fillMode = fillMode
        self.trimStart = trimStart
        self.trimEnd = trimEnd
        self.trimDuration = trimDuration
        self.offset = offset
        self.delay = delay
        self.speed = speed
    }

    public var action: ActionType?
    public var eventDefinitions: [ActionEventDefinition<ActionType>]
}

/// o estado dos eventos de uma reprodução (por conjunto de bases, que é único por reprodução)
@MainActor
internal final class _RKEstadoAcao {
    var ciclo = 0
    var iniciados: Set<Int> = []
    var terminados: Set<Int> = []
    var manipuladores: [Int: any ActionHandlerProtocol] = [:]
}

@MainActor internal var _rkEstadosAcao: [ObjectIdentifier: _RKEstadoAcao] = [:]

/// o que cada ação pronta faz a cada amostra do seu evento
internal protocol _RKAcaoExecutavel {
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double)
}

extension ActionAnimation: _RKAmostravel {
    @MainActor func _rkAplicar(c: TimeInterval, ciclo k: Int, em e: Entity, bases: _RKBases, peso: Double) {
        guard let acao = action else { return }
        let chave = ObjectIdentifier(bases)
        let estado = _rkEstadosAcao[chave] ?? _RKEstadoAcao()
        _rkEstadosAcao[chave] = estado
        if k != estado.ciclo {
            estado.ciclo = k
            estado.iniciados = []
            estado.terminados = []
        }
        let controlador = _rkReproducoes[e._rkID]?.first { $0._bases === bases }
        var alvo: BindTarget? = bindTarget
        if case .internal(let p) = bindTarget, p._chave.isEmpty { alvo = nil }
        for (i, ev) in eventDefinitions.enumerated() where c >= ev.startTime && !estado.terminados.contains(i) {
            let fim = ev.startTime + Swift.max(0, ev.duration)
            let p = ev.duration > 0 ? Swift.min(1, (c - ev.startTime) / ev.duration) : 1
            let comecou = !estado.iniciados.contains(i)
            if comecou { estado.iniciados.insert(i) }
            (acao as? _RKAcaoExecutavel)?._rkExecutar(progresso: p, duracao: ev.duration, inicio: comecou, em: e, alvo: alvo, bases: bases, peso: peso)
            guard let ctl = controlador else {
                if c >= fim { estado.terminados.insert(i) }
                continue
            }
            let evento = ActionEvent(_controlador: ctl, acao: acao, parametro: ev.parameter, alvo: e, invertido: speed < 0, inicio: ev.startTime, duracao: ev.duration)
            if comecou { _rkEmitirAcao(.started, evento, estado: estado, indice: i) }
            _rkEmitirAcao(.updated, evento, estado: estado, indice: i)
            if c >= fim {
                estado.terminados.insert(i)
                _rkEmitirAcao(.ended, evento, estado: estado, indice: i)
            }
        }
        if estado.terminados.count == eventDefinitions.count, repeatMode == .none { _rkEstadosAcao[chave] = nil }
    }
}

@MainActor
internal func _rkEmitirAcao<A: EntityAction>(_ tipo: ActionEventType, _ evento: ActionEvent<A>, estado: _RKEstadoAcao, indice: Int) {
    _rkAssinantesAcao[ObjectIdentifier(A.self)]?[tipo.rawValue]?(evento)
    if tipo == .started, let criar = _rkTravaAcoes.com({ _rkCriadoresManipulador[ObjectIdentifier(A.self)] }), let h = criar(evento) {
        estado.manipuladores[indice] = h
    }
    guard var h = estado.manipuladores[indice] else { return }
    _rkDespachar(&h, evento, tipo)
    estado.manipuladores[indice] = tipo == .ended ? nil : h
}

extension AnimationResource {
    @preconcurrency @MainActor public static func makeActionAnimation<T>(for action: T, duration: TimeInterval = 1.0, name: String = "", bindTarget: BindTarget? = nil, blendLayer: Int32 = 0, repeatMode: AnimationRepeatMode = .none, fillMode: AnimationFillMode = [], trimStart: TimeInterval? = nil, trimEnd: TimeInterval? = nil, trimDuration: TimeInterval? = nil, offset: TimeInterval = 0, delay: TimeInterval = 0, speed: Float = 1.0) throws -> AnimationResource where T: EntityAction {
        guard duration.isFinite, duration >= 0 else { throw _RKErro("makeActionAnimation: duração inválida (\(duration))") }
        let d = ActionAnimation(for: action, events: [ActionEventDefinition(startTime: 0, duration: duration)], name: name, bindTarget: bindTarget, blendLayer: blendLayer, repeatMode: repeatMode, fillMode: fillMode, trimStart: trimStart, trimEnd: trimEnd, trimDuration: trimDuration, offset: offset, delay: delay, speed: speed)
        return AnimationResource(_definicao: d, nome: name.isEmpty ? nil : name)
    }
}

// MARK: - auxiliares das ações de transformação

@MainActor
internal func _rkTransformBase(_ e: Entity, _ bases: _RKBases) -> Transform {
    bases.base(.transform, em: e, Transform.self) ?? e.transform
}

@MainActor
internal func _rkGravarTransform(_ t: Transform, aditiva: Bool, em e: Entity, bases: _RKBases, peso: Double) {
    _rkGravarValor(t, alvo: .transform, aditiva: aditiva, em: e, bases: bases, peso: peso)
}

internal func _rkEixo(_ v: SIMD3<Float>) -> SIMD3<Float> {
    simd_length(v) > 0 ? simd_normalize(v) : SIMD3<Float>(0, 1, 0)
}

// MARK: - SpinAction

public struct SpinAction: EntityAction, Codable {
    public var revolutions: Float
    public var localAxis: SIMD3<Float>
    public var timingFunction: AnimationTimingFunction
    public var isAdditive: Bool
    public var animatedValueType: (any AnimatableData.Type)? { Transform.self }

    public init(revolutions: Float, localAxis: SIMD3<Float> = [0, 1, 0], timingFunction: AnimationTimingFunction = .default, isAdditive: Bool = false) {
        self.revolutions = revolutions
        self.localAxis = localAxis
        self.timingFunction = timingFunction
        self.isAdditive = isAdditive
    }

    internal enum CodingKeys: String, CodingKey { case revolutions, localAxis, timingFunction, isAdditive }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(revolutions, forKey: .revolutions)
        try c.encode(timingFunction, forKey: .timingFunction)
        try c.encode(isAdditive, forKey: .isAdditive)
        try c.encode(localAxis, forKey: .localAxis)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        revolutions = try c.decode(Float.self, forKey: .revolutions)
        localAxis = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .localAxis) ?? [0, 1, 0]
        timingFunction = try c.decodeIfPresent(AnimationTimingFunction.self, forKey: .timingFunction) ?? .default
        isAdditive = try c.decodeIfPresent(Bool.self, forKey: .isAdditive) ?? false
    }
}

extension SpinAction: _RKAcaoExecutavel {
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        let angulo = Float(Double(revolutions) * 2 * Double.pi * timingFunction._rkValor(p))
        let q = simd_quatf(angle: angulo, axis: _rkEixo(localAxis))
        if isAdditive {
            _rkGravarTransform(Transform(rotation: q), aditiva: true, em: e, bases: bases, peso: peso)
        } else {
            var t = _rkTransformBase(e, bases)
            t.rotation = (t.rotation * q).normalized
            _rkGravarTransform(t, aditiva: false, em: e, bases: bases, peso: peso)
        }
    }
}

// MARK: - OrbitEntityAction

public struct OrbitEntityAction: EntityAction, Codable {
    public var pivotEntity: ActionEntityResolution
    public var revolutions: Float
    public var orbitalAxis: SIMD3<Float>
    public var isOrientedToPath: Bool
    public var animatedValueType: (any AnimatableData.Type)? { Transform.self }
    public var isAdditive: Bool

    /// o nome antigo de isOrientedToPath
    public var orientToPath: Bool {
        get { isOrientedToPath }
        set { isOrientedToPath = newValue }
    }

    public init(pivotEntity: ActionEntityResolution, revolutions: Float, orbitalAxis: SIMD3<Float> = [0, 1, 0], isOrientedToPath: Bool = false, isAdditive: Bool = false) {
        self.pivotEntity = pivotEntity
        self.revolutions = revolutions
        self.orbitalAxis = orbitalAxis
        self.isOrientedToPath = isOrientedToPath
        self.isAdditive = isAdditive
    }

    public init(pivotEntity: ActionEntityResolution, revolutions: Float, orbitalAxis: SIMD3<Float> = [0, 1, 0], orientToPath: Bool, isAdditive: Bool = false) {
        self.init(pivotEntity: pivotEntity, revolutions: revolutions, orbitalAxis: orbitalAxis, isOrientedToPath: orientToPath, isAdditive: isAdditive)
    }

    internal enum CodingKeys: String, CodingKey { case pivotEntity, revolutions, orbitalAxis, isOrientedToPath, isAdditive }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(pivotEntity, forKey: .pivotEntity)
        try c.encode(revolutions, forKey: .revolutions)
        try c.encode(orbitalAxis, forKey: .orbitalAxis)
        try c.encode(isOrientedToPath, forKey: .isOrientedToPath)
        try c.encode(isAdditive, forKey: .isAdditive)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        pivotEntity = try c.decodeIfPresent(ActionEntityResolution.self, forKey: .pivotEntity) ?? .sourceEntity
        revolutions = try c.decode(Float.self, forKey: .revolutions)
        orbitalAxis = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .orbitalAxis) ?? [0, 1, 0]
        isOrientedToPath = try c.decodeIfPresent(Bool.self, forKey: .isOrientedToPath) ?? false
        isAdditive = try c.decodeIfPresent(Bool.self, forKey: .isAdditive) ?? false
    }
}

extension OrbitEntityAction: _RKAcaoExecutavel {
    /// gira a posição em volta do pivô (no espaço do pai) pelo eixo orbital
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        let base = _rkTransformBase(e, bases)
        var centro = SIMD3<Float>(0, 0, 0)
        if let piv = _rkResolverAcao(pivotEntity, origem: e), piv !== e { centro = piv.position(relativeTo: e.parent) }
        let q = simd_quatf(angle: Float(Double(revolutions) * 2 * Double.pi * p), axis: _rkEixo(orbitalAxis))
        let nova = centro + q.act(base.translation - centro)
        if isAdditive {
            let delta = Transform(rotation: isOrientedToPath ? q : simd_quatf(ix: 0, iy: 0, iz: 0, r: 1), translation: nova - base.translation)
            _rkGravarTransform(delta, aditiva: true, em: e, bases: bases, peso: peso)
        } else {
            var t = base
            t.translation = nova
            if isOrientedToPath { t.rotation = (q * base.rotation).normalized }
            _rkGravarTransform(t, aditiva: false, em: e, bases: bases, peso: peso)
        }
    }
}

// MARK: - FromToByAction

public struct FromToByAction<Value>: EntityAction, Codable where Value: AnimatableData {
    public let from: Value?
    public let to: Value?
    public let by: Value?
    public var timingFunction: AnimationTimingFunction
    internal var _rkModo: FromToByAction<Value>.TransformMode

    public enum TransformMode: Equatable, Codable {
        case parent
        case local
        case scene
        case relative(to: ActionEntityResolution)
        public static var `default`: FromToByAction<Value>.TransformMode { .scene }
    }

    public var isAdditive: Bool
    public let isReversible: Bool
    public let animatedValueType: (any AnimatableData.Type)?

    internal init(_de: Value?, para: Value?, por: Value?, modo: FromToByAction<Value>.TransformMode, curva: AnimationTimingFunction, aditiva: Bool) {
        from = _de
        to = para
        by = por
        _rkModo = modo
        timingFunction = curva
        isAdditive = aditiva
        isReversible = true
        animatedValueType = Value.self
    }

    public init(from: Value? = nil, to: Value, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: from, para: to, por: nil, modo: .default, curva: timing, aditiva: isAdditive)
    }
    public init(from: Value? = nil, by: Value, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: from, para: nil, por: by, modo: .default, curva: timing, aditiva: isAdditive)
    }
    public init(from: Value, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: from, para: nil, por: nil, modo: .default, curva: timing, aditiva: isAdditive)
    }
    public init(to: Value, by: Value, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: nil, para: to, por: by, modo: .default, curva: timing, aditiva: isAdditive)
    }
}

extension FromToByAction where Value == Transform {
    public var mode: FromToByAction<Transform>.TransformMode? { _rkModo }

    public init(from: Value? = nil, to: Value, mode: FromToByAction<Value>.TransformMode = .default, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: from, para: to, por: nil, modo: mode, curva: timing, aditiva: isAdditive)
    }
    public init(from: Value, by: Value? = nil, mode: FromToByAction<Value>.TransformMode = .default, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: from, para: nil, por: by, modo: mode, curva: timing, aditiva: isAdditive)
    }
    public init(to: Value, by: Value, mode: FromToByAction<Value>.TransformMode = .default, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: nil, para: to, por: by, modo: mode, curva: timing, aditiva: isAdditive)
    }
    public init(by: Value, timing: AnimationTimingFunction = .linear, isAdditive: Bool = false) {
        self.init(_de: nil, para: nil, por: by, modo: .default, curva: timing, aditiva: isAdditive)
    }
}

extension FromToByAction {
    public enum DecodingErrors: Error {
        case unsupportedValueType
    }

    internal enum _Chaves: String, CodingKey { case timingFunction, isAdditive, transformMode, from, to, by }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _Chaves.self)
        guard let tipo = Value.self as? any Decodable.Type else { throw DecodingErrors.unsupportedValueType }
        func ler<T: Decodable>(_ t: T.Type, _ k: _Chaves) throws -> Value? { try c.decodeIfPresent(T.self, forKey: k) as? Value }
        let de = try ler(tipo, .from)
        let para = try ler(tipo, .to)
        let por = try ler(tipo, .by)
        let modo = try c.decodeIfPresent(TransformMode.self, forKey: .transformMode) ?? .default
        let curva = try c.decodeIfPresent(AnimationTimingFunction.self, forKey: .timingFunction) ?? .linear
        let aditiva = try c.decodeIfPresent(Bool.self, forKey: .isAdditive) ?? false
        self.init(_de: de, para: para, por: por, modo: modo, curva: curva, aditiva: aditiva)
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _Chaves.self)
        try c.encode(timingFunction, forKey: .timingFunction)
        try c.encode(isAdditive, forKey: .isAdditive)
        try c.encode(_rkModo, forKey: .transformMode)
        for (v, k) in [(from, _Chaves.from), (to, .to), (by, .by)] {
            guard let v else { continue }
            guard let cod = v as? any Encodable else {
                throw EncodingError.invalidValue(v, EncodingError.Context(codingPath: c.codingPath, debugDescription: "FromToByAction: \(Value.self) não é Encodable"))
            }
            try c.encode(cod, forKey: k)
        }
    }
}

extension FromToByAction: _RKAcaoExecutavel {
    /// leva um transform do espaço do modo para o espaço do pai da entidade
    @MainActor func _rkNoPai(_ t: Transform, em e: Entity, base: Transform) -> Transform {
        let pai = e.parent?._rkMatrizMundo() ?? _rkIdentidade4
        switch _rkModo {
        case .parent: return t
        case .local: return Transform(matrix: base.matrix * t.matrix)
        case .scene: return Transform(matrix: pai.inverse * t.matrix)
        case .relative(let r):
            let ref = _rkResolverAcao(r, origem: e)?._rkMatrizMundo() ?? _rkIdentidade4
            return Transform(matrix: pai.inverse * ref * t.matrix)
        }
    }

    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        guard let alvo = alvo ?? (Value.self == Transform.self ? .transform : nil), let (ent, a) = _rkResolver(alvo, em: e) else { return }
        let base = bases.base(a, em: ent, Value.self)
        func noPai(_ v: Value?) -> Value? {
            guard let v, let t = v as? Transform, let b = base as? Transform else { return v }
            return _rkNoPai(t, em: ent, base: b) as? Value
        }
        guard let de = noPai(from) ?? (isAdditive ? base?.__rk_animationIdentity : base) else { return }
        let para: Value
        if let t = noPai(to) { para = t }
        else if let b = by { para = de.__rk_combineForAnimation(with: b) }
        else if let b = base { para = b }
        else { return }
        let v = de.__rk_animationInterpolation(towards: para, t: timingFunction._rkValor(p))
        _rkGravarValor(v, alvo: alvo, aditiva: isAdditive, em: e, bases: bases, peso: peso)
    }
}

// MARK: - EmphasizeAction

public struct EmphasizeAction: EntityAction, Codable {
    public enum EmphasisAnimationStyle: Int, Codable {
        case basic
        case playful
        case wild
    }

    public enum EmphasisMotionType: Int, Codable {
        case pop
        case blink
        case bounce
        case flip
        case float
        case jiggle
        case pulse
        case spin
    }

    public var motionType: EmphasizeAction.EmphasisMotionType
    public var style: EmphasizeAction.EmphasisAnimationStyle
    public var animatedValueType: (any AnimatableData.Type)? { Transform.self }
    public var isAdditive: Bool

    public init(motionType: EmphasizeAction.EmphasisMotionType, style: EmphasizeAction.EmphasisAnimationStyle = .basic, isAdditive: Bool = false) {
        self.motionType = motionType
        self.style = style
        self.isAdditive = isAdditive
    }

    internal enum CodingKeys: String, CodingKey { case style, motionType, isAdditive }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(style, forKey: .style)
        try c.encode(motionType, forKey: .motionType)
        try c.encode(isAdditive, forKey: .isAdditive)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        motionType = try c.decode(EmphasisMotionType.self, forKey: .motionType)
        style = try c.decodeIfPresent(EmphasisAnimationStyle.self, forKey: .style) ?? .basic
        isAdditive = try c.decodeIfPresent(Bool.self, forKey: .isAdditive) ?? false
    }
}

extension EmphasizeAction: _RKAcaoExecutavel {
    /// movimentos próprios do mOS (não são as curvas do RealityKit): cada um volta ao transform de base no fim,
    /// e o estilo aumenta a amplitude (básico 1, brincalhão 1,6, exagerado 2,4)
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        let amp: Double = style == .basic ? 1 : (style == .playful ? 1.6 : 2.4)
        let arco = sin(Double.pi * p)
        let amortece = 1 - p
        var delta = Transform()
        switch motionType {
        case .pop:
            delta.scale = SIMD3<Float>(repeating: Float(1 + 0.3 * amp * arco))
        case .blink:
            // pisca pela opacidade: três ciclos que terminam visíveis
            let o = Float(0.5 + 0.5 * cos(2 * Double.pi * 3 * p))
            _rkGravarValor(o, alvo: .opacity, aditiva: false, em: e, bases: bases, peso: peso)
            return
        case .bounce:
            delta.translation.y = Float(0.1 * amp * abs(sin(2 * Double.pi * 2 * p)) * amortece)
        case .flip:
            delta.rotation = simd_quatf(angle: Float(2 * Double.pi * p), axis: [1, 0, 0])
        case .float:
            delta.translation.y = Float(0.05 * amp * arco)
        case .jiggle:
            delta.rotation = simd_quatf(angle: Float(0.15 * amp * sin(6 * Double.pi * p) * amortece), axis: [0, 0, 1])
        case .pulse:
            delta.scale = SIMD3<Float>(repeating: Float(1 + 0.1 * amp * abs(sin(2 * Double.pi * 2 * p))))
        case .spin:
            let voltas = style == .basic ? 1.0 : (style == .playful ? 2.0 : 3.0)
            delta.rotation = simd_quatf(angle: Float(2 * Double.pi * voltas * p), axis: [0, 1, 0])
        }
        if isAdditive {
            _rkGravarTransform(delta, aditiva: true, em: e, bases: bases, peso: peso)
        } else {
            let base = _rkTransformBase(e, bases)
            var t = base
            t.scale = base.scale * delta.scale
            t.rotation = (base.rotation * delta.rotation).normalized
            t.translation = base.translation + delta.translation
            _rkGravarTransform(t, aditiva: false, em: e, bases: bases, peso: peso)
        }
    }
}

// MARK: - BillboardAction

public struct BillboardAction: EntityAction, Codable {
    public struct Transition: Codable {
        public var duration: TimeInterval
        public var timingFunction: AnimationTimingFunction
        public init(duration: TimeInterval = 0, timingFunction: AnimationTimingFunction = .default) {
            self.duration = duration
            self.timingFunction = timingFunction
        }
        internal enum CodingKeys: String, CodingKey { case duration, timingFunction }
        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(duration, forKey: .duration)
            try c.encode(timingFunction, forKey: .timingFunction)
        }
        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            duration = try c.decodeIfPresent(TimeInterval.self, forKey: .duration) ?? 0
            timingFunction = try c.decodeIfPresent(AnimationTimingFunction.self, forKey: .timingFunction) ?? .default
        }
    }

    public var transitionIn: BillboardAction.Transition
    public var transitionOut: BillboardAction.Transition
    public var animatedValueType: (any AnimatableData.Type)? { Float.self }

    public init(transitionIn: BillboardAction.Transition = .init(), transitionOut: BillboardAction.Transition = .init()) {
        self.transitionIn = transitionIn
        self.transitionOut = transitionOut
    }

    internal enum CodingKeys: String, CodingKey { case transitionIn, transitionOut }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(transitionOut, forKey: .transitionOut)
        try c.encode(transitionIn, forKey: .transitionIn)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        transitionIn = try c.decodeIfPresent(Transition.self, forKey: .transitionIn) ?? .init()
        transitionOut = try c.decodeIfPresent(Transition.self, forKey: .transitionOut) ?? .init()
    }
}

extension BillboardAction: _RKAcaoExecutavel {
    /// liga o billboard pela mistura: sobe na entrada, fica em 1 e desce na saída
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        let t = p * duracao
        var f = 1.0
        if transitionIn.duration > 0, t < transitionIn.duration { f = transitionIn.timingFunction._rkValor(t / transitionIn.duration) }
        if transitionOut.duration > 0 {
            let inicioSaida = duracao - transitionOut.duration
            if t >= inicioSaida { f = Swift.min(f, 1 - transitionOut.timingFunction._rkValor(Swift.min(1, (t - inicioSaida) / transitionOut.duration))) }
        }
        var b = e.components[BillboardComponent.self] ?? BillboardComponent()
        b.blendFactor = Float(Swift.max(0, Swift.min(1, f)))
        e.components.set(b)
    }
}

// MARK: - SetEntityEnabledAction

public struct SetEntityEnabledAction: EntityAction, Codable {
    public var targetEntity: ActionEntityResolution
    public var isEnabled: Bool
    public var animatedValueType: (any AnimatableData.Type)? { nil }

    public init(targetEntity: ActionEntityResolution = .sourceEntity, isEnabled: Bool) {
        self.targetEntity = targetEntity
        self.isEnabled = isEnabled
    }

    internal enum CodingKeys: String, CodingKey { case targetEntity, isEnabled }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(targetEntity, forKey: .targetEntity)
        try c.encode(isEnabled, forKey: .isEnabled)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        targetEntity = try c.decodeIfPresent(ActionEntityResolution.self, forKey: .targetEntity) ?? .sourceEntity
        isEnabled = try c.decode(Bool.self, forKey: .isEnabled)
    }
}

extension SetEntityEnabledAction: _RKAcaoExecutavel {
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        guard inicio, let x = _rkResolverAcao(targetEntity, origem: e) else { return }
        x.isEnabled = isEnabled
    }
}

// MARK: - ImpulseAction

public struct ImpulseAction: EntityAction, Codable {
    public var targetEntity: ActionEntityResolution
    public var linearImpulse: SIMD3<Float>
    public var animatedValueType: (any AnimatableData.Type)? { nil }

    public init(targetEntity: ActionEntityResolution = .sourceEntity, linearImpulse: SIMD3<Float> = [0, 1, 0]) {
        self.targetEntity = targetEntity
        self.linearImpulse = linearImpulse
    }

    internal enum CodingKeys: String, CodingKey { case targetEntity, linearImpulse }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(targetEntity, forKey: .targetEntity)
        try c.encode(linearImpulse, forKey: .linearImpulse)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        targetEntity = try c.decodeIfPresent(ActionEntityResolution.self, forKey: .targetEntity) ?? .sourceEntity
        linearImpulse = try c.decodeIfPresent(SIMD3<Float>.self, forKey: .linearImpulse) ?? [0, 1, 0]
    }
}

extension ImpulseAction: _RKAcaoExecutavel {
    /// aplica o impulso uma vez, no começo, se o alvo tem corpo físico dinâmico (sem corpo, não faz nada, como no RealityKit)
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        guard inicio, let x = _rkResolverAcao(targetEntity, origem: e), let corpo = x as? any HasPhysicsBody else { return }
        corpo.applyLinearImpulse(linearImpulse, relativeTo: x.parent)
    }
}

// MARK: - PlayAnimationAction

public struct PlayAnimationAction: EntityAction, Codable {
    public var animationName: String
    public var transitionDuration: TimeInterval
    public var blendLayer: Int
    public var separateAnimatedValue: Bool
    public var handoffType: AnimationHandoffType
    public var targetEntity: ActionEntityResolution
    public var useParentedControllers: Bool
    public var animatedValueType: (any AnimatableData.Type)? { nil }

    public init(animationName: String, targetEntity: ActionEntityResolution = .sourceEntity, transitionDuration: TimeInterval = 0.0, blendLayer: Int = 0, separateAnimatedValue: Bool = true, useParentedControllers: Bool = false, handoffType: AnimationHandoffType = .compose) {
        self.animationName = animationName
        self.targetEntity = targetEntity
        self.transitionDuration = transitionDuration
        self.blendLayer = blendLayer
        self.separateAnimatedValue = separateAnimatedValue
        self.useParentedControllers = useParentedControllers
        self.handoffType = handoffType
    }

    internal enum CodingKeys: String, CodingKey {
        case animationName, transitionDuration, blendLayer, separateAnimatedValue, handoffType, targetEntity, useParentedControllers
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(animationName, forKey: .animationName)
        try c.encode(transitionDuration, forKey: .transitionDuration)
        try c.encode(blendLayer, forKey: .blendLayer)
        try c.encode(separateAnimatedValue, forKey: .separateAnimatedValue)
        try c.encode(handoffType, forKey: .handoffType)
        try c.encode(targetEntity, forKey: .targetEntity)
        try c.encode(useParentedControllers, forKey: .useParentedControllers)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        animationName = try c.decode(String.self, forKey: .animationName)
        transitionDuration = try c.decodeIfPresent(TimeInterval.self, forKey: .transitionDuration) ?? 0
        blendLayer = try c.decodeIfPresent(Int.self, forKey: .blendLayer) ?? 0
        separateAnimatedValue = try c.decodeIfPresent(Bool.self, forKey: .separateAnimatedValue) ?? true
        handoffType = try c.decodeIfPresent(AnimationHandoffType.self, forKey: .handoffType) ?? .compose
        targetEntity = try c.decodeIfPresent(ActionEntityResolution.self, forKey: .targetEntity) ?? .sourceEntity
        useParentedControllers = try c.decodeIfPresent(Bool.self, forKey: .useParentedControllers) ?? false
    }
}

extension PlayAnimationAction: _RKAcaoExecutavel {
    /// toca, no começo do evento, a animação com esse nome da biblioteca de animações do alvo
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        guard inicio, let x = _rkResolverAcao(targetEntity, origem: e),
              let lib = x.components[AnimationLibraryComponent.self], let anim = lib.animations[animationName] else { return }
        x.playAnimation(anim, transitionDuration: transitionDuration, blendLayerOffset: blendLayer, separateAnimatedValue: separateAnimatedValue, startsPaused: false, clock: nil, handoffType: handoffType)
    }
}

// MARK: - PlayAudioAction

public struct PlayAudioAction: EntityAction, Codable {
    public var targetEntity: ActionEntityResolution
    public var audioResourceName: String
    public var gain: Audio.Decibel
    public var useControlledPlayback: Bool
    public var animatedValueType: (any AnimatableData.Type)? { nil }

    public init(targetEntity: ActionEntityResolution = .sourceEntity, audioResourceName: String, gain: Audio.Decibel = 0, useControlledPlayback: Bool = true) {
        self.targetEntity = targetEntity
        self.audioResourceName = audioResourceName
        self.gain = gain
        self.useControlledPlayback = useControlledPlayback
    }

    internal enum CodingKeys: String, CodingKey { case targetEntity, audioResourceName, gain, useControlledPlayback }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(targetEntity, forKey: .targetEntity)
        try c.encode(audioResourceName, forKey: .audioResourceName)
        try c.encode(gain, forKey: .gain)
        try c.encode(useControlledPlayback, forKey: .useControlledPlayback)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        targetEntity = try c.decodeIfPresent(ActionEntityResolution.self, forKey: .targetEntity) ?? .sourceEntity
        audioResourceName = try c.decode(String.self, forKey: .audioResourceName)
        gain = try c.decodeIfPresent(Audio.Decibel.self, forKey: .gain) ?? 0
        useControlledPlayback = try c.decodeIfPresent(Bool.self, forKey: .useControlledPlayback) ?? true
    }
}

extension PlayAudioAction: _RKAcaoExecutavel {
    /// toca, no começo do evento, o recurso com esse nome da biblioteca de áudio do alvo, com o ganho pedido
    @MainActor func _rkExecutar(progresso p: Double, duracao: TimeInterval, inicio: Bool, em e: Entity, alvo: BindTarget?, bases: _RKBases, peso: Double) {
        guard inicio, let x = _rkResolverAcao(targetEntity, origem: e),
              let lib = x.components[AudioLibraryComponent.self], let recurso = lib.resources[audioResourceName] else { return }
        let ctl = x.playAudio(recurso)
        ctl.gain = gain
    }
}
