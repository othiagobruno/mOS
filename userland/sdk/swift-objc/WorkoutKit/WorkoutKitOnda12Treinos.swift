// mOS — overlay Swift do WorkoutKit, onda 12: os modelos de treino (WorkoutStep, IntervalStep, IntervalBlock,
// CustomWorkout, SingleGoalWorkout, PacerWorkout, SwimBikeRunWorkout) e o WorkoutPlan, com as declarações do
// WorkoutKit.swiftinterface do SDK. O dataRepresentation é um JSON versionado do mOS (o formato binário da Apple não é
// público): init(from:) lê de volta o que dataRepresentation escreveu e recusa outro conteúdo com um erro do Foundation.
import Foundation
import HealthKit

// ---------------------------------------------------------------- WorkoutStep

public struct WorkoutStep: Equatable, Hashable, @unchecked Sendable {
    public var goal: WorkoutGoal
    public var alert: (any WorkoutAlert)?
    @available(iOS 18.0, watchOS 11.0, *)
    public var displayName: String? {
        get { _nome }
        set { _nome = newValue }
    }
    internal var _nome: String?

    public init(goal: WorkoutGoal = .open, alert: (any WorkoutAlert)? = nil) {
        self.goal = goal
        self.alert = alert
        _nome = nil
    }

    @available(iOS 18.0, watchOS 11.0, *)
    public init(goal: WorkoutGoal = .open, alert: (any WorkoutAlert)? = nil, displayName: String? = nil) {
        self.goal = goal
        self.alert = alert
        _nome = displayName
    }

    public static func == (lhs: WorkoutStep, rhs: WorkoutStep) -> Bool {
        lhs.goal == rhs.goal && lhs._nome == rhs._nome && _wkMesmoAlerta(lhs.alert, rhs.alert)
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(goal)
        hasher.combine(_nome)
        if let alert { hasher.combine(AnyHashable(alert)) } else { hasher.combine(0) }
    }
}

internal func _wkMesmoAlerta(_ a: (any WorkoutAlert)?, _ b: (any WorkoutAlert)?) -> Bool {
    switch (a, b) {
    case (nil, nil): return true
    case (let x?, let y?): return AnyHashable(x) == AnyHashable(y)
    default: return false
    }
}

// ---------------------------------------------------------------- intervalos

public struct IntervalStep: Equatable, Hashable, Sendable {
    public enum Purpose: Sendable {
        case work
        case recovery
    }

    public var purpose: IntervalStep.Purpose
    public var step: WorkoutStep

    public init(_ purpose: IntervalStep.Purpose, step: WorkoutStep) {
        self.purpose = purpose
        self.step = step
    }

    public init(_ purpose: IntervalStep.Purpose, goal: WorkoutGoal = .open, alert: (any WorkoutAlert)? = nil) {
        self.purpose = purpose
        step = WorkoutStep(goal: goal, alert: alert)
    }

    public static func == (lhs: IntervalStep, rhs: IntervalStep) -> Bool { lhs.purpose == rhs.purpose && lhs.step == rhs.step }
    public func hash(into hasher: inout Hasher) { hasher.combine(purpose); hasher.combine(step) }
}

extension IntervalStep.Purpose: Equatable {}
extension IntervalStep.Purpose: Hashable {}

public struct IntervalBlock: Equatable, Hashable, Sendable {
    public var steps: [IntervalStep]
    internal var _iteracoes: Int

    /// um bloco roda pelo menos uma vez
    public var iterations: Int {
        get { _iteracoes }
        set { _iteracoes = max(1, newValue) }
    }

    public init(steps: [IntervalStep] = [], iterations: Int = 1) {
        self.steps = steps
        _iteracoes = max(1, iterations)
    }
}

// ---------------------------------------------------------------- CustomWorkout

public struct CustomWorkout: Equatable, Hashable, Sendable {
    /// os tipos que o app Exercício monta como treino personalizado
    internal static let _atividades: Set<UInt> = [
        HKWorkoutActivityType.running.rawValue, HKWorkoutActivityType.cycling.rawValue,
        HKWorkoutActivityType.walking.rawValue, HKWorkoutActivityType.hiking.rawValue,
        HKWorkoutActivityType.elliptical.rawValue, HKWorkoutActivityType.rowing.rawValue,
        HKWorkoutActivityType.stairClimbing.rawValue, HKWorkoutActivityType.highIntensityIntervalTraining.rawValue,
        HKWorkoutActivityType.mixedCardio.rawValue, HKWorkoutActivityType.swimming.rawValue,
        HKWorkoutActivityType.wheelchairWalkPace.rawValue, HKWorkoutActivityType.wheelchairRunPace.rawValue,
        HKWorkoutActivityType.crossTraining.rawValue, HKWorkoutActivityType.functionalStrengthTraining.rawValue,
        HKWorkoutActivityType.traditionalStrengthTraining.rawValue, HKWorkoutActivityType.coreTraining.rawValue,
        HKWorkoutActivityType.jumpRope.rawValue, HKWorkoutActivityType.kickboxing.rawValue,
        HKWorkoutActivityType.handCycling.rawValue, HKWorkoutActivityType.other.rawValue,
    ]

    public static func supportsActivity(_ activity: HKWorkoutActivityType) -> Bool { _atividades.contains(activity.rawValue) }

    public static func supportsAlert(_ alert: any WorkoutAlert, activity: HKWorkoutActivityType,
                                     location: HKWorkoutSessionLocationType = .unknown) -> Bool {
        supportsActivity(activity) && alert.supports(activity: activity, location: location)
    }

    public static func supportsGoal(_ goal: WorkoutGoal, activity: HKWorkoutActivityType,
                                    location: HKWorkoutSessionLocationType = .unknown) -> Bool {
        supportsActivity(activity) && goal._suportada(atividade: activity, local: location)
    }

    internal var _atividade: HKWorkoutActivityType
    internal var _local: HKWorkoutSessionLocationType
    internal var _aquecimento: WorkoutStep?
    internal var _blocos: [IntervalBlock]
    internal var _desaquecimento: WorkoutStep?

    public var activity: HKWorkoutActivityType {
        get { _atividade }
        set { _atividade = newValue }
    }
    public var location: HKWorkoutSessionLocationType {
        get { _local }
        set { _local = newValue }
    }
    public var displayName: String?
    public var warmup: WorkoutStep? {
        get { _aquecimento }
        set { _aquecimento = newValue }
    }
    public var blocks: [IntervalBlock] {
        get { _blocos }
        set { _blocos = newValue }
    }
    public var cooldown: WorkoutStep? {
        get { _desaquecimento }
        set { _desaquecimento = newValue }
    }

    public init(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType = .unknown, displayName: String? = nil,
                warmup: WorkoutStep? = nil, blocks: [IntervalBlock] = [], cooldown: WorkoutStep? = nil) {
        _atividade = activity
        _local = location
        self.displayName = displayName
        _aquecimento = warmup
        _blocos = blocks
        _desaquecimento = cooldown
    }

    public static func == (a: CustomWorkout, b: CustomWorkout) -> Bool {
        a._atividade == b._atividade && a._local == b._local && a.displayName == b.displayName &&
            a._aquecimento == b._aquecimento && a._blocos == b._blocos && a._desaquecimento == b._desaquecimento
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_atividade.rawValue); hasher.combine(_local.rawValue); hasher.combine(displayName)
        hasher.combine(_aquecimento); hasher.combine(_blocos); hasher.combine(_desaquecimento)
    }
}

// ---------------------------------------------------------------- SingleGoalWorkout

public struct SingleGoalWorkout: Equatable, Hashable, Sendable {
    public static func supportsActivity(_ activity: HKWorkoutActivityType) -> Bool {
        !_WKAtividades.semTreino.contains(activity.rawValue)
    }

    public static func supportsGoal(_ goal: WorkoutGoal, activity: HKWorkoutActivityType,
                                    location: HKWorkoutSessionLocationType = .unknown) -> Bool {
        supportsActivity(activity) && goal._suportada(atividade: activity, local: location)
    }

    internal var _atividade: HKWorkoutActivityType
    internal var _meta: WorkoutGoal

    public var activity: HKWorkoutActivityType {
        get { _atividade }
        set { _atividade = newValue }
    }
    public var location: HKWorkoutSessionLocationType
    public var swimmingLocation: HKWorkoutSwimmingLocationType
    public var goal: WorkoutGoal {
        get { _meta }
        set { _meta = newValue }
    }

    public init(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType = .unknown,
                swimmingLocation: HKWorkoutSwimmingLocationType = .unknown, goal: WorkoutGoal = .open) {
        _atividade = activity
        self.location = location
        self.swimmingLocation = swimmingLocation
        _meta = goal
    }

    public static func == (a: SingleGoalWorkout, b: SingleGoalWorkout) -> Bool {
        a._atividade == b._atividade && a.location == b.location && a.swimmingLocation == b.swimmingLocation && a._meta == b._meta
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_atividade.rawValue); hasher.combine(location.rawValue)
        hasher.combine(swimmingLocation.rawValue); hasher.combine(_meta)
    }
}

// ---------------------------------------------------------------- PacerWorkout

public struct PacerWorkout: Equatable, Hashable, @unchecked Sendable {
    /// o ritmo alvo pede distância e tempo: corrida, caminhada, ciclismo e cadeira de rodas
    public static func supportsActivity(_ activity: HKWorkoutActivityType) -> Bool {
        [HKWorkoutActivityType.running, .walking, .cycling, .wheelchairWalkPace, .wheelchairRunPace].contains(activity)
    }

    internal var _atividade: HKWorkoutActivityType
    internal var _distancia: Measurement<UnitLength>
    internal var _tempo: Measurement<UnitDuration>

    public var activity: HKWorkoutActivityType {
        get { _atividade }
        set { _atividade = newValue }
    }
    public var location: HKWorkoutSessionLocationType
    public var distance: Measurement<UnitLength> {
        get { _distancia }
        set { _distancia = newValue }
    }
    public var time: Measurement<UnitDuration> {
        get { _tempo }
        set { _tempo = newValue }
    }

    public init(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType = .unknown,
                distance: Measurement<UnitLength>, time: Measurement<UnitDuration>) {
        _atividade = activity
        self.location = location
        _distancia = distance
        _tempo = time
    }

    public static func == (a: PacerWorkout, b: PacerWorkout) -> Bool {
        a._atividade == b._atividade && a.location == b.location && a._distancia == b._distancia && a._tempo == b._tempo
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(_atividade.rawValue); hasher.combine(location.rawValue)
        hasher.combine(_distancia); hasher.combine(_tempo)
    }
}

// ---------------------------------------------------------------- SwimBikeRunWorkout

public struct SwimBikeRunWorkout: Equatable, Hashable, Sendable {
    public enum Activity: Equatable, Hashable, Sendable {
        case swimming(HKWorkoutSwimmingLocationType)
        case cycling(HKWorkoutSessionLocationType)
        case running(HKWorkoutSessionLocationType)

        public static func == (a: SwimBikeRunWorkout.Activity, b: SwimBikeRunWorkout.Activity) -> Bool {
            switch (a, b) {
            case (.swimming(let x), .swimming(let y)): return x == y
            case (.cycling(let x), .cycling(let y)), (.running(let x), .running(let y)): return x == y
            default: return false
            }
        }

        public func hash(into hasher: inout Hasher) {
            switch self {
            case .swimming(let l): hasher.combine(0); hasher.combine(l.rawValue)
            case .cycling(let l): hasher.combine(1); hasher.combine(l.rawValue)
            case .running(let l): hasher.combine(2); hasher.combine(l.rawValue)
            }
        }

        internal var _disciplina: Int {
            switch self {
            case .swimming: return 0
            case .cycling: return 1
            case .running: return 2
            }
        }
    }

    /// uma prova multiesporte tem ao menos duas etapas, sem duas seguidas da mesma modalidade (a transição entre
    /// etapas é que separa as modalidades)
    public static func supportsActivityOrdering(_ activities: [SwimBikeRunWorkout.Activity]) -> Bool {
        guard activities.count >= 2 else { return false }
        for i in 1..<activities.count where activities[i]._disciplina == activities[i - 1]._disciplina { return false }
        return true
    }

    internal var _etapas: [SwimBikeRunWorkout.Activity]

    public var activities: [SwimBikeRunWorkout.Activity] {
        get { _etapas }
        set { _etapas = newValue }
    }
    public var displayName: String?

    public init(activities: [SwimBikeRunWorkout.Activity], displayName: String? = nil) {
        _etapas = activities
        self.displayName = displayName
    }

    public static func == (a: SwimBikeRunWorkout, b: SwimBikeRunWorkout) -> Bool {
        a._etapas == b._etapas && a.displayName == b.displayName
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(_etapas); hasher.combine(displayName) }
}

// ---------------------------------------------------------------- WorkoutPlan

public struct WorkoutPlan: Equatable, Hashable, Sendable, Identifiable {
    public var workout: WorkoutPlan.Workout
    public var id: UUID

    public enum Workout: Equatable, Hashable, Sendable {
        case goal(SingleGoalWorkout)
        case custom(CustomWorkout)
        case pacer(PacerWorkout)
        case swimBikeRun(SwimBikeRunWorkout)

        public var activity: HKWorkoutActivityType {
            switch self {
            case .goal(let w): return w.activity
            case .custom(let w): return w.activity
            case .pacer(let w): return w.activity
            case .swimBikeRun: return .swimBikeRun
            }
        }

        public static func == (a: WorkoutPlan.Workout, b: WorkoutPlan.Workout) -> Bool {
            switch (a, b) {
            case (.goal(let x), .goal(let y)): return x == y
            case (.custom(let x), .custom(let y)): return x == y
            case (.pacer(let x), .pacer(let y)): return x == y
            case (.swimBikeRun(let x), .swimBikeRun(let y)): return x == y
            default: return false
            }
        }

        public func hash(into hasher: inout Hasher) {
            switch self {
            case .goal(let w): hasher.combine(0); hasher.combine(w)
            case .custom(let w): hasher.combine(1); hasher.combine(w)
            case .pacer(let w): hasher.combine(2); hasher.combine(w)
            case .swimBikeRun(let w): hasher.combine(3); hasher.combine(w)
            }
        }
    }

    public init(_ workout: WorkoutPlan.Workout, id: UUID = UUID()) {
        self.workout = workout
        self.id = id
    }

    public init(from data: Data) throws {
        let p = try JSONDecoder().decode(_WKPlano.self, from: data)
        guard p.versao == _WKPlano.versaoAtual else {
            throw CocoaError(.coderReadCorrupt)
        }
        self = try p.plano()
    }

    public var dataRepresentation: Data {
        get throws {
            let e = JSONEncoder()
            e.outputFormatting = [.sortedKeys]
            return try e.encode(_WKPlano(self))
        }
    }

    public static func == (a: WorkoutPlan, b: WorkoutPlan) -> Bool { a.id == b.id && a.workout == b.workout }

    public typealias ID = UUID

    public func hash(into hasher: inout Hasher) { hasher.combine(workout); hasher.combine(id) }
}
