// mOS — overlay Swift do WorkoutKit, onda 12: o formato de dados do WorkoutPlan.dataRepresentation (um JSON
// versionado do mOS, Codable por estruturas internas; a API pública do SDK não declara os modelos Codable). As
// unidades vão pelo símbolo e voltam para a unidade padrão do Foundation com esse símbolo; um símbolo desconhecido
// volta como o valor convertido para a unidade base da dimensão.
import Foundation
import HealthKit

internal struct _WKMedida: Codable {
    var valor: Double
    var simbolo: String
    var base: Double

    init<U: Dimension>(_ m: Measurement<U>) {
        valor = m.value
        simbolo = String._unconditionallyBridgeFromObjectiveC(m.unit.symbol as NSString)
        base = m.unit.converter.baseUnitValue(fromValue: m.value)
    }

    init<U: Dimension>(_ valor: Double, _ u: U) { self.init(Measurement(value: valor, unit: u)) }

    func medida<U: Dimension>(_ conhecidas: [U]) -> Measurement<U> {
        for u in conhecidas where String._unconditionallyBridgeFromObjectiveC(u.symbol as NSString) == simbolo {
            return Measurement(value: valor, unit: u)
        }
        let b = U.baseUnit()
        return Measurement(value: base, unit: b)
    }
}

internal enum _WKUnidades {
    static var comprimento: [UnitLength] {
        [.meters, .kilometers, .centimeters, .millimeters, .miles, .yards, .feet, .inches, .nauticalMiles]
    }
    static var duracao: [UnitDuration] { [.seconds, .minutes, .hours, .milliseconds] }
    static var energia: [UnitEnergy] { [.kilocalories, .calories, .kilojoules, .joules, .kilowattHours] }
    static var potencia: [UnitPower] { [.watts, .kilowatts, .milliwatts, .horsepower] }
    static var velocidade: [UnitSpeed] { [.metersPerSecond, .kilometersPerHour, .milesPerHour, .knots] }
    static var frequencia: [UnitFrequency] { [_wkPorMinuto, .hertz, .millihertz, .kilohertz] }
}

internal struct _WKMeta: Codable {
    var tipo: String
    var a: _WKMedida?
    var b: _WKMedida?

    init(_ g: WorkoutGoal) {
        switch g {
        case .open: tipo = "open"
        case .distance(let v, let u): tipo = "distance"; a = _WKMedida(v, u)
        case .time(let v, let u): tipo = "time"; a = _WKMedida(v, u)
        case .energy(let v, let u): tipo = "energy"; a = _WKMedida(v, u)
        case .poolSwimDistanceWithTime(let d, let t): tipo = "poolSwimDistanceWithTime"; a = _WKMedida(d); b = _WKMedida(t)
        }
    }

    func meta() throws -> WorkoutGoal {
        switch tipo {
        case "open": return .open
        case "distance":
            guard let a else { throw CocoaError(.coderValueNotFound) }
            let m = a.medida(_WKUnidades.comprimento)
            return .distance(m.value, m.unit)
        case "time":
            guard let a else { throw CocoaError(.coderValueNotFound) }
            let m = a.medida(_WKUnidades.duracao)
            return .time(m.value, m.unit)
        case "energy":
            guard let a else { throw CocoaError(.coderValueNotFound) }
            let m = a.medida(_WKUnidades.energia)
            return .energy(m.value, m.unit)
        case "poolSwimDistanceWithTime":
            guard let a, let b else { throw CocoaError(.coderValueNotFound) }
            return .poolSwimDistanceWithTime(a.medida(_WKUnidades.comprimento), b.medida(_WKUnidades.duracao))
        default: throw CocoaError(.coderReadCorrupt)
        }
    }
}

internal struct _WKAlerta: Codable {
    var tipo: String
    var metrica: String
    var zona: Int?
    var a: _WKMedida?
    var b: _WKMedida?

    init?(_ alerta: (any WorkoutAlert)?) {
        guard let alerta else { return nil }
        metrica = alerta.metric == .average ? "average" : "current"
        switch alerta {
        case let x as HeartRateRangeAlert: tipo = "heartRateRange"; a = _WKMedida(x.target.lowerBound); b = _WKMedida(x.target.upperBound)
        case let x as HeartRateZoneAlert: tipo = "heartRateZone"; zona = x.zone
        case let x as CadenceThresholdAlert: tipo = "cadenceThreshold"; a = _WKMedida(x.target)
        case let x as CadenceRangeAlert: tipo = "cadenceRange"; a = _WKMedida(x.target.lowerBound); b = _WKMedida(x.target.upperBound)
        case let x as PowerThresholdAlert: tipo = "powerThreshold"; a = _WKMedida(x.target)
        case let x as PowerRangeAlert: tipo = "powerRange"; a = _WKMedida(x.target.lowerBound); b = _WKMedida(x.target.upperBound)
        case let x as PowerZoneAlert: tipo = "powerZone"; zona = x.zone
        case let x as SpeedThresholdAlert: tipo = "speedThreshold"; a = _WKMedida(x.target)
        case let x as SpeedRangeAlert: tipo = "speedRange"; a = _WKMedida(x.target.lowerBound); b = _WKMedida(x.target.upperBound)
        default: return nil   // um alerta definido fora do WorkoutKit não tem representação
        }
    }

    func alerta() throws -> any WorkoutAlert {
        let met: WorkoutAlertMetric = metrica == "average" ? .average : .current
        func par<U: Dimension>(_ k: [U]) throws -> ClosedRange<Measurement<U>> {
            guard let a, let b else { throw CocoaError(.coderValueNotFound) }
            let x = a.medida(k), y = b.medida(k)
            guard x <= y else { throw CocoaError(.coderReadCorrupt) }
            return x...y
        }
        func um<U: Dimension>(_ k: [U]) throws -> Measurement<U> {
            guard let a else { throw CocoaError(.coderValueNotFound) }
            return a.medida(k)
        }
        switch tipo {
        case "heartRateRange": return HeartRateRangeAlert(target: try par(_WKUnidades.frequencia))
        case "heartRateZone": return HeartRateZoneAlert(zone: zona ?? 1)
        case "cadenceThreshold": return CadenceThresholdAlert(target: try um(_WKUnidades.frequencia))
        case "cadenceRange": return CadenceRangeAlert(target: try par(_WKUnidades.frequencia))
        case "powerThreshold": return PowerThresholdAlert(target: try um(_WKUnidades.potencia), metric: met)
        case "powerRange": return PowerRangeAlert(target: try par(_WKUnidades.potencia), metric: met)
        case "powerZone": return PowerZoneAlert(zone: zona ?? 1)
        case "speedThreshold": return SpeedThresholdAlert(target: try um(_WKUnidades.velocidade), metric: met)
        case "speedRange": return SpeedRangeAlert(target: try par(_WKUnidades.velocidade), metric: met)
        default: throw CocoaError(.coderReadCorrupt)
        }
    }
}

internal struct _WKPasso: Codable {
    var meta: _WKMeta
    var alerta: _WKAlerta?
    var nome: String?

    init(_ s: WorkoutStep) {
        meta = _WKMeta(s.goal)
        alerta = _WKAlerta(s.alert)
        nome = s._nome
    }

    func passo() throws -> WorkoutStep {
        var s = WorkoutStep(goal: try meta.meta(), alert: try alerta?.alerta())
        s._nome = nome
        return s
    }
}

internal struct _WKBloco: Codable {
    var passos: [_WKPasso]
    var trabalho: [Bool]
    var iteracoes: Int

    init(_ b: IntervalBlock) {
        passos = b.steps.map { _WKPasso($0.step) }
        trabalho = b.steps.map { $0.purpose == .work }
        iteracoes = b.iterations
    }

    func bloco() throws -> IntervalBlock {
        guard passos.count == trabalho.count else { throw CocoaError(.coderReadCorrupt) }
        var steps: [IntervalStep] = []
        for (p, w) in zip(passos, trabalho) { steps.append(IntervalStep(w ? .work : .recovery, step: try p.passo())) }
        return IntervalBlock(steps: steps, iterations: iteracoes)
    }
}

internal struct _WKEtapa: Codable {
    var modalidade: Int
    var local: Int

    init(_ a: SwimBikeRunWorkout.Activity) {
        switch a {
        case .swimming(let l): modalidade = 0; local = l.rawValue
        case .cycling(let l): modalidade = 1; local = l.rawValue
        case .running(let l): modalidade = 2; local = l.rawValue
        }
    }

    func etapa() throws -> SwimBikeRunWorkout.Activity {
        switch modalidade {
        case 0: return .swimming(HKWorkoutSwimmingLocationType(rawValue: local) ?? .unknown)
        case 1: return .cycling(HKWorkoutSessionLocationType(rawValue: local) ?? .unknown)
        case 2: return .running(HKWorkoutSessionLocationType(rawValue: local) ?? .unknown)
        default: throw CocoaError(.coderReadCorrupt)
        }
    }
}

internal struct _WKPlano: Codable {
    static let versaoAtual = 1

    var versao: Int
    var id: UUID
    var tipo: String
    var atividade: UInt
    var local: Int?
    var localNatacao: Int?
    var nome: String?
    var meta: _WKMeta?
    var aquecimento: _WKPasso?
    var blocos: [_WKBloco]?
    var desaquecimento: _WKPasso?
    var distancia: _WKMedida?
    var tempo: _WKMedida?
    var etapas: [_WKEtapa]?

    init(_ p: WorkoutPlan) {
        versao = _WKPlano.versaoAtual
        id = p.id
        atividade = p.workout.activity.rawValue
        switch p.workout {
        case .goal(let w):
            tipo = "goal"; local = w.location.rawValue; localNatacao = w.swimmingLocation.rawValue; meta = _WKMeta(w.goal)
        case .custom(let w):
            tipo = "custom"; local = w.location.rawValue; nome = w.displayName
            aquecimento = w.warmup.map(_WKPasso.init); blocos = w.blocks.map(_WKBloco.init)
            desaquecimento = w.cooldown.map(_WKPasso.init)
        case .pacer(let w):
            tipo = "pacer"; local = w.location.rawValue; distancia = _WKMedida(w.distance); tempo = _WKMedida(w.time)
        case .swimBikeRun(let w):
            tipo = "swimBikeRun"; nome = w.displayName; etapas = w.activities.map(_WKEtapa.init)
        }
    }

    func plano() throws -> WorkoutPlan {
        guard let act = HKWorkoutActivityType(rawValue: atividade) else { throw CocoaError(.coderReadCorrupt) }
        let loc = HKWorkoutSessionLocationType(rawValue: local ?? 1) ?? .unknown
        let w: WorkoutPlan.Workout
        switch tipo {
        case "goal":
            guard let meta else { throw CocoaError(.coderValueNotFound) }
            w = .goal(SingleGoalWorkout(activity: act, location: loc,
                                        swimmingLocation: HKWorkoutSwimmingLocationType(rawValue: localNatacao ?? 0) ?? .unknown,
                                        goal: try meta.meta()))
        case "custom":
            w = .custom(CustomWorkout(activity: act, location: loc, displayName: nome, warmup: try aquecimento?.passo(),
                                      blocks: try (blocos ?? []).map { try $0.bloco() }, cooldown: try desaquecimento?.passo()))
        case "pacer":
            guard let distancia, let tempo else { throw CocoaError(.coderValueNotFound) }
            w = .pacer(PacerWorkout(activity: act, location: loc, distance: distancia.medida(_WKUnidades.comprimento),
                                    time: tempo.medida(_WKUnidades.duracao)))
        case "swimBikeRun":
            w = .swimBikeRun(SwimBikeRunWorkout(activities: try (etapas ?? []).map { try $0.etapa() }, displayName: nome))
        default: throw CocoaError(.coderReadCorrupt)
        }
        return WorkoutPlan(w, id: id)
    }
}
