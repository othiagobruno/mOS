// mOS — overlay Swift do GroupActivities, onda 14: a parte espacial (SpatialTemplatePreference, os modelos de
// assento SpatialTemplate*, o SystemCoordinator com ParticipantState e Configuration, GroupSession.systemCoordinator),
// o GroupActivityAssociationKind, Participant.isNearbyWithLocalParticipant e o NSItemProvider.registerGroupActivity,
// com as assinaturas do GroupActivities.swiftinterface do SDK; o código é do mOS.
//
// O SDK marca a parte espacial como só do visionOS (macOS indisponível), mas o binário do Mac a exporta; aqui ela
// funciona como num aparelho sem Persona espacial: o coordenador existe para cada sessão, guarda a configuração e o
// papel pedido, e o estado local fica com isSpatial == false e sem assento (seat/pose nil), porque o assento só é
// dado a quem participa com Persona espacial. Sem conversa (FaceTime) não há participantes remotos nem próximos.
import Foundation
import Dispatch
import CoreGraphics
import Spatial
import Observation

// MARK: - SpatialTemplatePreference

@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
public struct SpatialTemplatePreference: CustomStringConvertible, Sendable {
    internal enum _Tipo: @unchecked Sendable {
        case nenhum
        case ladoALado
        case conversa
        case aoRedor
        case proprio(any SpatialTemplate)
    }

    internal let _tipo: _Tipo
    /// a extensão do conteúdo (em metros) que o sistema deixa livre à frente dos assentos; nil: a padrão do modelo
    internal let _extensao: CGFloat?

    internal init(_tipo: _Tipo, _extensao: CGFloat? = nil) {
        self._tipo = _tipo
        self._extensao = _extensao
    }

    // no corpo do tipo (e não numa extensão) para sair o descritor de propriedade de cada uma
    public static let none = SpatialTemplatePreference(_tipo: .nenhum)
    public static let sideBySide = SpatialTemplatePreference(_tipo: .ladoALado)
    public static let conversational = SpatialTemplatePreference(_tipo: .conversa)
    @available(visionOS 2.0, *)
    @available(iOS, unavailable)
    @available(watchOS, unavailable)
    @available(tvOS, unavailable)
    @available(macOS, unavailable)
    public static let surround = SpatialTemplatePreference(_tipo: .aoRedor)

    public var description: String {
        var s: String
        switch _tipo {
        case .nenhum: s = "none"
        case .ladoALado: s = "sideBySide"
        case .conversa: s = "conversational"
        case .aoRedor: s = "surround"
        case .proprio(let modelo): s = "custom(\(type(of: modelo)))"
        }
        if let e = _extensao { s += ".contentExtent(\(e))" }
        return s
    }

    /// os assentos que o modelo põe à volta do app, na ordem em que o sistema os distribui
    internal var _elementos: [any SpatialTemplateElement] {
        switch _tipo {
        case .nenhum:
            return []
        case .ladoALado:
            // uma fila de frente para o app, a 2 m dele
            return (0..<5).map { i in
                SpatialTemplateSeatElement(position: SpatialTemplateElementPosition.app.offsetBy(x: Double(i - 2), z: 2))
            }
        case .conversa:
            // um semicírculo de frente para o centro, com o app num dos lados
            return (0..<5).map { i in
                let a = Double.pi * (0.25 + 0.125 * Double(i))
                return SpatialTemplateSeatElement(position: SpatialTemplateElementPosition.app.offsetBy(x: -2 * cos(a), z: 2 * sin(a)))
            }
        case .aoRedor:
            // um círculo em volta do conteúdo, todos olhando para o centro
            return (0..<6).map { i in
                let a = 2 * Double.pi * Double(i) / 6
                return SpatialTemplateSeatElement(position: SpatialTemplateElementPosition.app.offsetBy(x: 2 * sin(a), z: 2 * cos(a)))
            }
        case .proprio(let modelo):
            return modelo.elements
        }
    }
}

@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
extension SpatialTemplatePreference {
    @available(visionOS 2.0, *)
    @available(iOS, unavailable)
    @available(watchOS, unavailable)
    @available(tvOS, unavailable)
    @available(macOS, unavailable)
    public static func custom(_ spatialTemplate: any SpatialTemplate) -> SpatialTemplatePreference {
        SpatialTemplatePreference(_tipo: .proprio(spatialTemplate))
    }

    public func contentExtent(_ contentExtent: CGFloat) -> SpatialTemplatePreference {
        SpatialTemplatePreference(_tipo: _tipo, _extensao: Swift.max(0, contentExtent))
    }
}

// MARK: - papéis, modelos e elementos

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public protocol SpatialTemplateRole: Hashable, Sendable {
    var roleIdentifier: String { get }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension SpatialTemplateRole where Self: RawRepresentable, Self.RawValue == String {
    public var roleIdentifier: String { rawValue }
}

/// o identificador de um papel opcional (para comparar e misturar no hash papéis de tipos diferentes)
@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
internal func _gaIdPapel(_ papel: (any SpatialTemplateRole)?) -> String? {
    guard let papel else { return nil }
    return String(reflecting: type(of: papel)) + "." + papel.roleIdentifier
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public protocol SpatialTemplate: Sendable {
    var configuration: SpatialTemplateConfiguration { get }
    var elements: [any SpatialTemplateElement] { get }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension SpatialTemplate {
    public var configuration: SpatialTemplateConfiguration { SpatialTemplateConfiguration() }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public struct SpatialTemplateConfiguration: Hashable, Sendable {
    public let defaultInitiatorRole: (any SpatialTemplateRole)?

    public init(defaultInitiatorRole: (any SpatialTemplateRole)? = nil) {
        self.defaultInitiatorRole = defaultInitiatorRole
    }

    public static func == (lhs: SpatialTemplateConfiguration, rhs: SpatialTemplateConfiguration) -> Bool {
        _gaIdPapel(lhs.defaultInitiatorRole) == _gaIdPapel(rhs.defaultInitiatorRole)
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_gaIdPapel(defaultInitiatorRole))
    }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public protocol SpatialTemplateElement: Hashable, Sendable {
    var position: SpatialTemplateElementPosition { get }
    var direction: SpatialTemplateElementDirection { get }
    var role: (any SpatialTemplateRole)? { get }
    var _output: _SpatialTemplateElementOutput { get }
}

/// o que o sistema lê de um elemento para montar o assento: lugar no chão (x, z em metros, a partir do app),
/// para onde o assento olha (ângulo em radianos no plano xz, 0 = olhando para -z) e o papel
@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public struct _SpatialTemplateElementOutput: Sendable {
    internal let _x: Double
    internal let _z: Double
    internal let _angulo: Double
    internal let _papel: String?
    internal let _ehAssento: Bool
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public struct SpatialTemplateSeatElement: SpatialTemplateElement {
    public let position: SpatialTemplateElementPosition
    public let direction: SpatialTemplateElementDirection
    public let role: (any SpatialTemplateRole)?

    public var _output: _SpatialTemplateElementOutput {
        _SpatialTemplateElementOutput(_x: position._x, _z: position._z, _angulo: direction._angulo(em: position),
                                      _papel: role?.roleIdentifier, _ehAssento: true)
    }

    public init(position: SpatialTemplateElementPosition, direction: SpatialTemplateElementDirection = .lookingAt(.app),
                role: (any SpatialTemplateRole)? = nil) {
        self.position = position
        self.direction = direction
        self.role = role
    }

    public static func == (lhs: SpatialTemplateSeatElement, rhs: SpatialTemplateSeatElement) -> Bool {
        lhs.position == rhs.position && lhs.direction == rhs.direction && _gaIdPapel(lhs.role) == _gaIdPapel(rhs.role)
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(position)
        hasher.combine(direction)
        hasher.combine(_gaIdPapel(role))
    }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension SpatialTemplateElement where Self == SpatialTemplateSeatElement {
    public static func seat(position: SpatialTemplateElementPosition, direction: SpatialTemplateElementDirection = .lookingAt(.app),
                            role: (any SpatialTemplateRole)? = nil) -> Self {
        SpatialTemplateSeatElement(position: position, direction: direction, role: role)
    }
}

// MARK: - posição, direção e eixo

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public struct SpatialTemplateElementAxis: Hashable, Sendable {
    /// o ângulo do eixo no plano xz (radianos, 0 = -z)
    internal let _angulo: Double

    public static let x = SpatialTemplateElementAxis(_angulo: Double.pi / 2)
    public static let z = SpatialTemplateElementAxis(_angulo: 0)

    public static func == (a: SpatialTemplateElementAxis, b: SpatialTemplateElementAxis) -> Bool { a._angulo == b._angulo }
    public func hash(into hasher: inout Hasher) { hasher.combine(_angulo) }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public struct SpatialTemplateElementPosition: Hashable, Sendable {
    /// o deslocamento a partir do app, em metros, no plano do chão
    internal let _x: Double
    internal let _z: Double

    /// o lugar do próprio app (a origem do modelo)
    public static var app: SpatialTemplateElementPosition { SpatialTemplateElementPosition(_x: 0, _z: 0) }

    public func offsetBy(x: Double, z: Double) -> SpatialTemplateElementPosition {
        SpatialTemplateElementPosition(_x: _x + x, _z: _z + z)
    }

    public static func == (a: SpatialTemplateElementPosition, b: SpatialTemplateElementPosition) -> Bool {
        a._x == b._x && a._z == b._z
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_x)
        hasher.combine(_z)
    }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
public struct SpatialTemplateElementDirection: Hashable, Sendable {
    internal enum _Base: Hashable, Sendable {
        case olharPara(Double, Double)
        case alinhado(Double)
    }

    internal let _base: _Base
    /// a rotação somada à base, em radianos (sentido anti-horário visto de cima)
    internal let _rotacao: Double

    public static func lookingAt(_ position: SpatialTemplateElementPosition) -> SpatialTemplateElementDirection {
        SpatialTemplateElementDirection(_base: .olharPara(position._x, position._z), _rotacao: 0)
    }

    public static func lookingAt(_ element: any SpatialTemplateElement) -> SpatialTemplateElementDirection {
        lookingAt(element.position)
    }

    public static func alignedWith(appAxis: SpatialTemplateElementAxis) -> SpatialTemplateElementDirection {
        SpatialTemplateElementDirection(_base: .alinhado(appAxis._angulo), _rotacao: 0)
    }

    public static func + (lhs: SpatialTemplateElementDirection, rhs: Angle2D) -> SpatialTemplateElementDirection {
        lhs.rotatedBy(rhs)
    }

    public func rotatedBy(_ rotationAngle: Angle2D) -> SpatialTemplateElementDirection {
        SpatialTemplateElementDirection(_base: _base, _rotacao: _rotacao + rotationAngle.radians)
    }

    /// o ângulo final de quem está em `posicao`
    internal func _angulo(em posicao: SpatialTemplateElementPosition) -> Double {
        switch _base {
        case .alinhado(let a):
            return a + _rotacao
        case .olharPara(let x, let z):
            let dx = x - posicao._x, dz = z - posicao._z
            if dx == 0 && dz == 0 { return _rotacao }
            return atan2(-dx, -dz) + _rotacao
        }
    }

    public static func == (a: SpatialTemplateElementDirection, b: SpatialTemplateElementDirection) -> Bool {
        a._base == b._base && a._rotacao == b._rotacao
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_base)
        hasher.combine(_rotacao)
    }
}

// MARK: - SystemCoordinator

@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
final public class SystemCoordinator: @unchecked Sendable {
    internal let _fila = DispatchQueue(label: "mos.groupactivities.coordenador")
    internal var _config = SystemCoordinator.Configuration()
    internal var _papel: (any SpatialTemplateRole)?
    internal var _remotos: [Participant: SystemCoordinator.ParticipantState] = [:]
    internal let _mudancas = _GACanal<SystemCoordinator.ParticipantState>()

    internal init() {}

    /// sem Persona espacial (o mOS não tem), o participante local não é espacial e não ganha assento nem pose
    final public var localParticipantState: SystemCoordinator.ParticipantState {
        let papel = _fila.sync { self._papel }
        return SystemCoordinator.ParticipantState(isSpatial: false, seat: nil, pose: nil, role: papel)
    }

    @available(visionOS 26.0, *)
    final public var remoteParticipantStates: [Participant: SystemCoordinator.ParticipantState] {
        _fila.sync { self._remotos }
    }

    /// o estado atual e depois cada mudança dele (papel pedido ou largado); termina quando a sessão acaba
    final public var localParticipantStates: SystemCoordinator.ParticipantStates {
        SystemCoordinator.ParticipantStates(_coordenador: self)
    }

    public struct Configuration: Sendable {
        public var spatialTemplatePreference: SpatialTemplatePreference
        public var supportsGroupImmersiveSpace: Bool

        public init() {
            spatialTemplatePreference = .none
            supportsGroupImmersiveSpace = false
        }
    }

    final public var configuration: SystemCoordinator.Configuration {
        get { _fila.sync { self._config } }
        set { _fila.sync { self._config = newValue } }
    }

    /// pede um papel do modelo de assentos; o estado local passa a ter o papel
    @available(visionOS 2.0, *)
    final public func assignRole(_ role: some SpatialTemplateRole) {
        let mudou = _fila.sync { () -> Bool in
            if _gaIdPapel(self._papel) == _gaIdPapel(role) { return false }
            self._papel = role
            return true
        }
        if mudou { _mudancas.enviar(localParticipantState) }
    }

    @available(visionOS 2.0, *)
    final public func resignRole() {
        let mudou = _fila.sync { () -> Bool in
            if self._papel == nil { return false }
            self._papel = nil
            return true
        }
        if mudou { _mudancas.enviar(localParticipantState) }
    }

    deinit {
        _mudancas.fechar()
    }
}

@available(visionOS, unavailable)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension SystemCoordinator: Observation.Observable {}

@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension SystemCoordinator {
    public struct ParticipantState: Equatable, Sendable {
        public let isSpatial: Bool
        @available(visionOS 2.0, *)
        public let seat: SystemCoordinator.ParticipantState.Seat?
        @available(visionOS 26.0, *)
        public let pose: Pose3D?
        @available(visionOS 2.0, *)
        public let role: (any SpatialTemplateRole)?

        internal init(isSpatial: Bool, seat: SystemCoordinator.ParticipantState.Seat?, pose: Pose3D?, role: (any SpatialTemplateRole)?) {
            self.isSpatial = isSpatial
            self.seat = seat
            self.pose = pose
            self.role = role
        }

        public static func == (lhs: SystemCoordinator.ParticipantState, rhs: SystemCoordinator.ParticipantState) -> Bool {
            lhs.isSpatial == rhs.isSpatial && lhs.seat == rhs.seat && lhs.pose == rhs.pose
                && _gaIdPapel(lhs.role) == _gaIdPapel(rhs.role)
        }
    }
}

@available(visionOS 2.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension SystemCoordinator.ParticipantState {
    public struct Seat: Hashable, Sendable {
        public let pose: Pose3D
        public let role: (any SpatialTemplateRole)?

        internal init(pose: Pose3D, role: (any SpatialTemplateRole)?) {
            self.pose = pose
            self.role = role
        }

        public static func == (lhs: SystemCoordinator.ParticipantState.Seat, rhs: SystemCoordinator.ParticipantState.Seat) -> Bool {
            lhs.pose == rhs.pose && _gaIdPapel(lhs.role) == _gaIdPapel(rhs.role)
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(pose)
            hasher.combine(_gaIdPapel(role))
        }
    }
}

@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension SystemCoordinator {
    public struct ParticipantStates: AsyncSequence, @unchecked Sendable {
        public typealias Element = SystemCoordinator.ParticipantState
        internal let _coordenador: SystemCoordinator

        public func makeAsyncIterator() -> SystemCoordinator.ParticipantStates.Iterator {
            let inscricao = _GAInscricao(_coordenador._mudancas)
            return Iterator(_atual: _coordenador.localParticipantState, _inscricao: inscricao)
        }

        public struct Iterator: AsyncIteratorProtocol, @unchecked Sendable {
            internal var _atual: SystemCoordinator.ParticipantState?
            internal let _inscricao: _GAInscricao<SystemCoordinator.ParticipantState>

            public mutating func next() async -> SystemCoordinator.ParticipantStates.Element? {
                if let a = _atual {
                    _atual = nil
                    return a
                }
                return await _inscricao.proximo()
            }

            public typealias Element = SystemCoordinator.ParticipantStates.Element
        }

        public typealias AsyncIterator = SystemCoordinator.ParticipantStates.Iterator
    }
}

/// um coordenador por sessão, criado na primeira consulta e solto quando a sessão acaba
@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
internal final class _GACoordenadores: @unchecked Sendable {
    internal static let compartilhado = _GACoordenadores()
    private let _fila = DispatchQueue(label: "mos.groupactivities.coordenadores")
    private var _porSessao: [UUID: SystemCoordinator] = [:]

    internal func coordenador<A: GroupActivity>(_ sessao: GroupSession<A>) -> SystemCoordinator? {
        if case .invalidated = sessao.state { return nil }
        let (c, novo) = _fila.sync { () -> (SystemCoordinator, Bool) in
            if let c = self._porSessao[sessao.id] { return (c, false) }
            let c = SystemCoordinator()
            self._porSessao[sessao.id] = c
            return (c, true)
        }
        if novo {
            let id = sessao.id
            sessao._quandoInvalidar { [weak self] in
                guard let self else { return }
                let solto = self._fila.sync { self._porSessao.removeValue(forKey: id) }
                solto?._mudancas.fechar()
            }
        }
        return c
    }
}

@available(visionOS 1.0, *)
@available(iOS, unavailable)
@available(watchOS, unavailable)
@available(tvOS, unavailable)
@available(macOS, unavailable)
extension GroupSession {
    /// nil depois que a sessão acaba
    final public var systemCoordinator: SystemCoordinator? {
        get async { _GACoordenadores.compartilhado.coordenador(self) }
    }
}

// MARK: - GroupActivityAssociationKind

@available(visionOS 26.0, *)
@available(iOS, unavailable)
@available(macOS, unavailable)
@available(macCatalyst, unavailable)
@available(tvOS, unavailable)
@available(watchOS, unavailable)
public struct GroupActivityAssociationKind: Sendable, Hashable {
    internal let _tipo: String
    internal let _identificador: String

    /// a cena principal do app, identificada por `identifier`
    public static func primary(_ identifier: String) -> GroupActivityAssociationKind {
        GroupActivityAssociationKind(_tipo: "primary", _identificador: identifier)
    }

    public static func == (a: GroupActivityAssociationKind, b: GroupActivityAssociationKind) -> Bool {
        a._tipo == b._tipo && a._identificador == b._identificador
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_tipo)
        hasher.combine(_identificador)
    }
}

// MARK: - participantes próximos

/// os participantes que o transporte da conversa diz estarem perto deste aparelho; sem conversa (o mOS não tem
/// FaceTime), ninguém
internal final class _GAProximidade: @unchecked Sendable {
    internal static let compartilhado = _GAProximidade()
    private let _fila = DispatchQueue(label: "mos.groupactivities.proximidade")
    private var _proximos: Set<UUID> = []

    internal func contem(_ id: UUID) -> Bool { _fila.sync { self._proximos.contains(id) } }
}

extension Participant {
    @available(iOS 26.0, visionOS 26.0, *)
    @available(macOS, unavailable)
    @available(macCatalyst, unavailable)
    @available(tvOS, unavailable)
    @available(watchOS, unavailable)
    public var isNearbyWithLocalParticipant: Bool {
        _GAProximidade.compartilhado.contem(id)
    }
}

// MARK: - NSItemProvider

/// o tipo que o macOS usa para levar uma atividade num NSItemProvider (medido no macOS 27)
internal let _gaTipoDaAtividade = "com.apple.group-activities.activity"

/// o pacote de uma atividade no NSItemProvider: identificador, a atividade (Codable) e os metadados, em JSON
internal struct _GAPacoteAtividade: Codable {
    let activityIdentifier: String
    let activity: Data
    let metadata: GroupActivityMetadata
}

internal func _gaEmpacotar<A: GroupActivity>(_ atividade: A) async throws -> Data {
    let corpo = try JSONEncoder().encode(atividade)
    let pacote = _GAPacoteAtividade(activityIdentifier: A.activityIdentifier, activity: corpo, metadata: await atividade.metadata)
    return try JSONEncoder().encode(pacote)
}

@objc extension NSItemProvider {
    @available(iOS 15.4, macCatalyst 15.4, macOS 13.0, *)
    @available(watchOS, unavailable)
    @available(tvOS, unavailable)
    @nonobjc public func registerGroupActivity<ActivityType>(preparationHandler: @escaping () async throws -> ActivityType)
        where ActivityType: GroupActivity {
        let preparar = _GACaixa(preparationHandler)
        registerDataRepresentation(forTypeIdentifier: _gaTipoDaAtividade._bridgeToObjectiveC(), visibility: .all) { conclusao in
            let fim = _GACaixa(conclusao)
            Task {
                do {
                    let atividade = try await preparar.valor()
                    fim.valor(try await _gaEmpacotar(atividade)._bridgeToObjectiveC(), nil)
                } catch {
                    fim.valor(nil, error as NSError)
                }
            }
            return nil
        }
    }

    @available(iOS 15.4, macCatalyst 15.4, macOS 13.0, *)
    @available(watchOS, unavailable)
    @available(tvOS, unavailable)
    @nonobjc public func registerGroupActivity<ActivityType>(_ activity: ActivityType) where ActivityType: GroupActivity {
        let atividade = _GACaixa(activity)
        registerGroupActivity(preparationHandler: { atividade.valor })
    }
}

/// leva um valor não Sendable para dentro de uma Task (o NSItemProvider chama o bloco uma vez por pedido)
internal final class _GACaixa<Valor>: @unchecked Sendable {
    internal let valor: Valor
    internal init(_ valor: Valor) { self.valor = valor }
}
