// mOS — overlay Swift do WorkoutKit, onda 12: WorkoutScheduler, ScheduledWorkoutPlan, StateError, o
// WorkoutPlan.openInWorkoutApp() e o HKWorkout.workoutPlan, com as declarações do WorkoutKit.swiftinterface do SDK.
// Agendar treinos manda o plano para o app Exercício de um Apple Watch pareado. O mOS roda como um Mac: não há
// relógio pareado nem app Exercício, então isSupported é false, a autorização não passa de .notDetermined para
// .authorized (o pedido responde .restricted) e a agenda só aceita treinos depois de autorizada, como no macOS.
import Dispatch
import Foundation
import HealthKit

// ---------------------------------------------------------------- StateError

public enum StateError: Error {
    case watchNotPaired
    case workoutApplicationNotInstalled
}

extension StateError: Equatable {}
extension StateError: Hashable {}

// ---------------------------------------------------------------- ScheduledWorkoutPlan

public struct ScheduledWorkoutPlan: Equatable, Hashable, Sendable {
    public var plan: WorkoutPlan
    internal var _data: DateComponents
    internal var _concluido: Bool

    public var date: DateComponents {
        get { _data }
        set { _data = newValue }
    }
    public var complete: Bool {
        get { _concluido }
        set { _concluido = newValue }
    }

    public init(_ plan: WorkoutPlan, date: DateComponents) {
        self.plan = plan
        _data = date
        _concluido = false
    }

    public static func == (a: ScheduledWorkoutPlan, b: ScheduledWorkoutPlan) -> Bool {
        a.plan == b.plan && a._data == b._data && a._concluido == b._concluido
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(plan); hasher.combine(_data); hasher.combine(_concluido) }
}

// ---------------------------------------------------------------- WorkoutScheduler

@_hasMissingDesignatedInitializers
final public class WorkoutScheduler: @unchecked Sendable {
    public static let shared: WorkoutScheduler = WorkoutScheduler(_interno: ())
    /// o limite documentado de treinos agendados de um app
    public static let maxAllowedScheduledWorkoutCount: Int = 15

    /// precisa de um Apple Watch pareado com o app Exercício; um Mac não tem
    public static var isSupported: Bool { false }

    private let _fila = DispatchQueue(label: "mos.workoutkit.agenda")
    private var _agenda: [ScheduledWorkoutPlan] = []
    private var _estado: AuthorizationState = .notDetermined

    internal init(_interno: Void) {}

    final public var scheduledWorkouts: [ScheduledWorkoutPlan] {
        get async { _fila.sync { _agenda } }
    }

    /// sem autorização (ou acima do limite) o pedido é ignorado, como no WorkoutKit
    final public func schedule(_ workout: WorkoutPlan, at: DateComponents) async {
        _fila.sync {
            guard _estado == .authorized, WorkoutScheduler.isSupported else { return }
            if let i = _agenda.firstIndex(where: { $0.plan.id == workout.id && $0.date == at }) {
                _agenda[i].plan = workout
                return
            }
            guard _agenda.count < WorkoutScheduler.maxAllowedScheduledWorkoutCount else { return }
            _agenda.append(ScheduledWorkoutPlan(workout, date: at))
        }
    }

    final public func remove(_ workout: WorkoutPlan, at: DateComponents) async {
        _fila.sync { _agenda.removeAll { $0.plan.id == workout.id && $0.date == at } }
    }

    final public func markComplete(_ workout: WorkoutPlan, at: DateComponents) async {
        _fila.sync {
            for i in _agenda.indices where _agenda[i].plan.id == workout.id && _agenda[i].date == at {
                _agenda[i].complete = true
            }
        }
    }

    final public func removeAllWorkouts() async {
        _fila.sync { _agenda.removeAll() }
    }

    deinit {}
}

extension WorkoutScheduler {
    public enum AuthorizationState: Int {
        case notDetermined
        case restricted
        case denied
        case authorized
    }

    final public var authorizationState: WorkoutScheduler.AuthorizationState {
        get async { _fila.sync { _estado } }
    }

    /// sem relógio pareado o sistema não pode conceder: a resposta é .restricted (o app não pode mudar isso)
    final public func requestAuthorization() async -> WorkoutScheduler.AuthorizationState {
        _fila.sync {
            if !WorkoutScheduler.isSupported { _estado = .restricted }
            return _estado
        }
    }
}

// ---------------------------------------------------------------- abrir no app Exercício

extension WorkoutPlan {
    /// abre o plano no app Exercício do relógio; sem relógio pareado lança StateError.watchNotPaired
    @available(watchOS 10.0, *)
    @available(iOS, unavailable)
    public func openInWorkoutApp() async throws {
        guard WorkoutScheduler.isSupported else { throw StateError.watchNotPaired }
        throw StateError.workoutApplicationNotInstalled
    }
}

// ---------------------------------------------------------------- HKWorkout.workoutPlan

/// a chave de metadados em que o mOS guarda o dataRepresentation do plano que gerou o treino
internal let _wkChavePlano = "_MOSWorkoutKitWorkoutPlan"

extension HKWorkout {
    /// o plano que gerou o treino, quando ele veio do app Exercício; um treino gravado sem plano dá nil
    public var workoutPlan: WorkoutPlan? {
        get async throws {
            guard let md = metadata, let d = md.object(forKey: _wkNS(_wkChavePlano)) as? NSData else { return nil }
            return try WorkoutPlan(from: Data._unconditionallyBridgeFromObjectiveC(d))
        }
    }
}
