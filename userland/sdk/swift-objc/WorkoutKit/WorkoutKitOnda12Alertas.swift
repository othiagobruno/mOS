// mOS — overlay Swift do WorkoutKit, onda 12: metas (WorkoutGoal) e alertas (WorkoutAlert e as nove structs de
// frequência cardíaca, cadência, potência e velocidade), com as declarações do WorkoutKit.swiftinterface do SDK.
// Os alvos viram HKQuantity nas unidades do HealthKit (count/min, W, m/s), sobre o HKUnit/HKQuantity do libSystem
// (healthkit_unit.c). As regras de suporte por atividade seguem o que o app Exercício aceita em cada tipo de treino.
import Foundation
import HealthKit

// ---------------------------------------------------------------- utilitários internos

internal func _wkNS(_ s: String) -> NSString { s._bridgeToObjectiveC() }

internal func _wkQuantidade(_ valor: Double, _ unidade: String) -> HKQuantity {
    HKQuantity(unit: HKUnit(from: _wkNS(unidade)), doubleValue: valor)
}

/// count/min: a unidade de frequência do HealthKit para batimentos e cadência (1 count/min = 1/60 Hz)
nonisolated(unsafe) internal let _wkPorMinuto: UnitFrequency =
    UnitFrequency(symbol: _wkNS("count/min"), converter: UnitConverterLinear(coefficient: 1.0 / 60.0))

/// valor de uma medida na unidade base da dimensão (Hz, W, m/s, m, s, J)
internal func _wkBase<U: Dimension>(_ m: Measurement<U>) -> Double { m.unit.converter.baseUnitValue(fromValue: m.value) }

internal enum _WKAtividades {
    /// atividades com distância (GPS, pedômetro ou contagem de voltas)
    static let comDistancia: Set<UInt> = [
        HKWorkoutActivityType.running.rawValue, HKWorkoutActivityType.walking.rawValue,
        HKWorkoutActivityType.cycling.rawValue, HKWorkoutActivityType.hiking.rawValue,
        HKWorkoutActivityType.swimming.rawValue, HKWorkoutActivityType.wheelchairWalkPace.rawValue,
        HKWorkoutActivityType.wheelchairRunPace.rawValue, HKWorkoutActivityType.rowing.rawValue,
        HKWorkoutActivityType.crossCountrySkiing.rawValue, HKWorkoutActivityType.downhillSkiing.rawValue,
        HKWorkoutActivityType.snowboarding.rawValue, HKWorkoutActivityType.paddleSports.rawValue,
        HKWorkoutActivityType.skatingSports.rawValue, HKWorkoutActivityType.handCycling.rawValue,
    ]
    /// atividades com velocidade medida
    static let comVelocidade: Set<UInt> = [
        HKWorkoutActivityType.running.rawValue, HKWorkoutActivityType.walking.rawValue,
        HKWorkoutActivityType.cycling.rawValue, HKWorkoutActivityType.hiking.rawValue,
        HKWorkoutActivityType.wheelchairWalkPace.rawValue, HKWorkoutActivityType.wheelchairRunPace.rawValue,
        HKWorkoutActivityType.handCycling.rawValue,
    ]
    /// atividades com potência e cadência (sensor de bicicleta ou a potência de corrida do relógio)
    static let comPotencia: Set<UInt> = [HKWorkoutActivityType.cycling.rawValue, HKWorkoutActivityType.running.rawValue]
    static let comCadencia: Set<UInt> = [HKWorkoutActivityType.cycling.rawValue, HKWorkoutActivityType.running.rawValue]

    /// os tipos que não são um exercício em si: não dão treino de meta única nem personalizado
    static let semTreino: Set<UInt> = [
        HKWorkoutActivityType.swimBikeRun.rawValue, HKWorkoutActivityType.transition.rawValue,
        HKWorkoutActivityType.rest.rawValue, HKWorkoutActivityType.group.rawValue,
        HKWorkoutActivityType.preparationAndRecovery.rawValue,
    ]
}

// ---------------------------------------------------------------- WorkoutAlertMetric

public enum WorkoutAlertMetric: Equatable, Hashable, Sendable {
    case current
    case average

    /// a unidade count/min do HealthKit como UnitFrequency
    public static var countPerMinute: UnitFrequency { _wkPorMinuto }
}

// ---------------------------------------------------------------- WorkoutGoal

public enum WorkoutGoal: Equatable, Hashable, @unchecked Sendable {
    case open
    case distance(Double, UnitLength)
    case time(Double, UnitDuration)
    case energy(Double, UnitEnergy)
    @available(iOS 18.0, watchOS 11.0, *)
    case poolSwimDistanceWithTime(Measurement<UnitLength>, Measurement<UnitDuration>)

    public static func == (lhs: WorkoutGoal, rhs: WorkoutGoal) -> Bool {
        switch (lhs, rhs) {
        case (.open, .open): return true
        case (.distance(let a, let u), .distance(let b, let v)): return a == b && u.isEqual(v)
        case (.time(let a, let u), .time(let b, let v)): return a == b && u.isEqual(v)
        case (.energy(let a, let u), .energy(let b, let v)): return a == b && u.isEqual(v)
        case (.poolSwimDistanceWithTime(let d1, let t1), .poolSwimDistanceWithTime(let d2, let t2)):
            return d1 == d2 && t1 == t2
        default: return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .open: hasher.combine(0)
        case .distance(let v, let u): hasher.combine(1); hasher.combine(v); hasher.combine(u)
        case .time(let v, let u): hasher.combine(2); hasher.combine(v); hasher.combine(u)
        case .energy(let v, let u): hasher.combine(3); hasher.combine(v); hasher.combine(u)
        case .poolSwimDistanceWithTime(let d, let t): hasher.combine(4); hasher.combine(d); hasher.combine(t)
        }
    }

    /// a meta só vale com valor positivo e finito
    internal var _valida: Bool {
        switch self {
        case .open: return true
        case .distance(let v, _), .time(let v, _), .energy(let v, _): return v.isFinite && v > 0
        case .poolSwimDistanceWithTime(let d, let t):
            return d.value.isFinite && d.value > 0 && t.value.isFinite && t.value > 0
        }
    }

    internal func _suportada(atividade: HKWorkoutActivityType, local: HKWorkoutSessionLocationType) -> Bool {
        guard _valida else { return false }
        switch self {
        case .open, .time, .energy: return true
        case .distance: return _WKAtividades.comDistancia.contains(atividade.rawValue)
        case .poolSwimDistanceWithTime:
            // só natação em piscina (no WorkoutKit a piscina é o local indoor ou o desconhecido da natação)
            return atividade == .swimming && local != .outdoor
        }
    }
}

// ---------------------------------------------------------------- WorkoutAlert

public protocol WorkoutAlert: Hashable, Sendable {
    var metric: WorkoutAlertMetric { get }
    func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool
}

// ---------------------------------------------------------------- frequência cardíaca

public struct HeartRateRangeAlert: WorkoutAlert, @unchecked Sendable {
    public var target: ClosedRange<Measurement<UnitFrequency>>
    public var metric: WorkoutAlertMetric { .current }

    public init(target: ClosedRange<Measurement<UnitFrequency>>) { self.target = target }

    public var targetQuantityLowerBound: HKQuantity {
        _wkQuantidade(target.lowerBound.converted(to: _wkPorMinuto).value, "count/min")
    }
    public var targetQuantityUpperBound: HKQuantity {
        _wkQuantidade(target.upperBound.converted(to: _wkPorMinuto).value, "count/min")
    }

    /// a frequência cardíaca vem do sensor do relógio: vale em qualquer atividade
    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        !_WKAtividades.semTreino.contains(activity.rawValue)
    }

    public static func == (a: HeartRateRangeAlert, b: HeartRateRangeAlert) -> Bool { a.target == b.target }
    public func hash(into hasher: inout Hasher) { hasher.combine(target.lowerBound); hasher.combine(target.upperBound) }
}

extension WorkoutAlert where Self == HeartRateRangeAlert {
    public static func heartRate(_ range: ClosedRange<Double>, unit: UnitFrequency = WorkoutAlertMetric.countPerMinute) -> Self {
        HeartRateRangeAlert(target: Measurement(value: range.lowerBound, unit: unit)...Measurement(value: range.upperBound, unit: unit))
    }
}

public struct HeartRateZoneAlert: WorkoutAlert {
    public var zone: Int
    public var metric: WorkoutAlertMetric { .current }

    public init(zone: Int) { self.zone = zone }

    /// as zonas do relógio vão de 1 a 5
    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        (1...5).contains(zone) && !_WKAtividades.semTreino.contains(activity.rawValue)
    }

    public static func == (a: HeartRateZoneAlert, b: HeartRateZoneAlert) -> Bool { a.zone == b.zone }
    public func hash(into hasher: inout Hasher) { hasher.combine(zone) }
}

extension WorkoutAlert where Self == HeartRateZoneAlert {
    public static func heartRate(zone: Int) -> Self { HeartRateZoneAlert(zone: zone) }
}

// ---------------------------------------------------------------- cadência

public struct CadenceThresholdAlert: WorkoutAlert, @unchecked Sendable {
    public var target: Measurement<UnitFrequency>
    public var metric: WorkoutAlertMetric { .current }

    public init(target: Measurement<UnitFrequency>) { self.target = target }

    public var targetQuantity: HKQuantity { _wkQuantidade(target.converted(to: _wkPorMinuto).value, "count/min") }

    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        _WKAtividades.comCadencia.contains(activity.rawValue)
    }

    public static func == (a: CadenceThresholdAlert, b: CadenceThresholdAlert) -> Bool { a.target == b.target }
    public func hash(into hasher: inout Hasher) { hasher.combine(target) }
}

extension WorkoutAlert where Self == CadenceThresholdAlert {
    public static func cadence(_ value: Double, unit: UnitFrequency = WorkoutAlertMetric.countPerMinute) -> Self {
        CadenceThresholdAlert(target: Measurement(value: value, unit: unit))
    }
}

public struct CadenceRangeAlert: WorkoutAlert, @unchecked Sendable {
    public var target: ClosedRange<Measurement<UnitFrequency>>
    public var metric: WorkoutAlertMetric { .current }

    public init(target: ClosedRange<Measurement<UnitFrequency>>) { self.target = target }

    public var targetQuantityLowerBound: HKQuantity {
        _wkQuantidade(target.lowerBound.converted(to: _wkPorMinuto).value, "count/min")
    }
    public var targetQuantityUpperBound: HKQuantity {
        _wkQuantidade(target.upperBound.converted(to: _wkPorMinuto).value, "count/min")
    }

    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        _WKAtividades.comCadencia.contains(activity.rawValue)
    }

    public static func == (a: CadenceRangeAlert, b: CadenceRangeAlert) -> Bool { a.target == b.target }
    public func hash(into hasher: inout Hasher) { hasher.combine(target.lowerBound); hasher.combine(target.upperBound) }
}

extension WorkoutAlert where Self == CadenceRangeAlert {
    public static func cadence(_ range: ClosedRange<Double>, unit: UnitFrequency = WorkoutAlertMetric.countPerMinute) -> Self {
        CadenceRangeAlert(target: Measurement(value: range.lowerBound, unit: unit)...Measurement(value: range.upperBound, unit: unit))
    }
}

// ---------------------------------------------------------------- potência

public struct PowerThresholdAlert: WorkoutAlert, @unchecked Sendable {
    public var target: Measurement<UnitPower>
    internal var _metrica: WorkoutAlertMetric

    public var metric: WorkoutAlertMetric {
        get { _metrica }
        @available(iOS 17.4, macCatalyst 18.0, macOS 15.0, watchOS 10.4, *)
        set { _metrica = newValue }
    }

    public init(target: Measurement<UnitPower>) {
        self.target = target
        _metrica = .current
    }

    @available(iOS 17.4, macCatalyst 18.0, macOS 15.0, watchOS 10.4, *)
    public init(target: Measurement<UnitPower>, metric: WorkoutAlertMetric) {
        self.target = target
        _metrica = metric
    }

    public var targetQuantity: HKQuantity { _wkQuantidade(_wkBase(target), "W") }

    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        _WKAtividades.comPotencia.contains(activity.rawValue)
    }

    public static func == (a: PowerThresholdAlert, b: PowerThresholdAlert) -> Bool {
        a.target == b.target && a._metrica == b._metrica
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(target); hasher.combine(_metrica) }
}

extension WorkoutAlert where Self == PowerThresholdAlert {
    public static func power(_ value: Double, unit: UnitPower) -> Self {
        PowerThresholdAlert(target: Measurement(value: value, unit: unit))
    }

    @available(iOS 17.4, macCatalyst 18.0, macOS 15.0, watchOS 10.4, *)
    public static func power(_ value: Double, unit: UnitPower, metric: WorkoutAlertMetric) -> Self {
        PowerThresholdAlert(target: Measurement(value: value, unit: unit), metric: metric)
    }
}

public struct PowerRangeAlert: WorkoutAlert, @unchecked Sendable {
    public var target: ClosedRange<Measurement<UnitPower>>
    internal var _metrica: WorkoutAlertMetric

    public var metric: WorkoutAlertMetric {
        get { _metrica }
        @available(iOS 17.4, macCatalyst 18.0, macOS 15.0, watchOS 10.4, *)
        set { _metrica = newValue }
    }

    public init(target: ClosedRange<Measurement<UnitPower>>) {
        self.target = target
        _metrica = .current
    }

    @available(iOS 17.4, macCatalyst 18.0, macOS 15.0, watchOS 10.4, *)
    public init(target: ClosedRange<Measurement<UnitPower>>, metric: WorkoutAlertMetric) {
        self.target = target
        _metrica = metric
    }

    public var targetQuantityLowerBound: HKQuantity { _wkQuantidade(_wkBase(target.lowerBound), "W") }
    public var targetQuantityUpperBound: HKQuantity { _wkQuantidade(_wkBase(target.upperBound), "W") }

    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        _WKAtividades.comPotencia.contains(activity.rawValue)
    }

    public static func == (a: PowerRangeAlert, b: PowerRangeAlert) -> Bool { a.target == b.target && a._metrica == b._metrica }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(target.lowerBound); hasher.combine(target.upperBound); hasher.combine(_metrica)
    }
}

extension WorkoutAlert where Self == PowerRangeAlert {
    public static func power(_ range: ClosedRange<Double>, unit: UnitPower) -> Self {
        PowerRangeAlert(target: Measurement(value: range.lowerBound, unit: unit)...Measurement(value: range.upperBound, unit: unit))
    }

    @available(iOS 17.4, macCatalyst 18.0, macOS 15.0, watchOS 10.4, *)
    public static func power(_ range: ClosedRange<Double>, unit: UnitPower, metric: WorkoutAlertMetric) -> Self {
        PowerRangeAlert(target: Measurement(value: range.lowerBound, unit: unit)...Measurement(value: range.upperBound, unit: unit),
                        metric: metric)
    }
}

public struct PowerZoneAlert: WorkoutAlert {
    public var zone: Int
    public var metric: WorkoutAlertMetric { .current }

    public init(zone: Int) { self.zone = zone }

    /// as zonas de potência vão de 1 a 6
    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        (1...6).contains(zone) && _WKAtividades.comPotencia.contains(activity.rawValue)
    }

    public static func == (a: PowerZoneAlert, b: PowerZoneAlert) -> Bool { a.zone == b.zone }
    public func hash(into hasher: inout Hasher) { hasher.combine(zone) }
}

extension WorkoutAlert where Self == PowerZoneAlert {
    public static func power(zone: Int) -> Self { PowerZoneAlert(zone: zone) }
}

// ---------------------------------------------------------------- velocidade

public struct SpeedThresholdAlert: WorkoutAlert, @unchecked Sendable {
    public var target: Measurement<UnitSpeed>
    public var metric: WorkoutAlertMetric

    public init(target: Measurement<UnitSpeed>, metric: WorkoutAlertMetric) {
        self.target = target
        self.metric = metric
    }

    public var targetQuantity: HKQuantity { _wkQuantidade(_wkBase(target), "m/s") }

    /// velocidade pede deslocamento medido: em ambiente fechado só a média (do pedômetro) vale
    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        guard _WKAtividades.comVelocidade.contains(activity.rawValue) else { return false }
        return location != .indoor || metric == .average
    }

    public static func == (a: SpeedThresholdAlert, b: SpeedThresholdAlert) -> Bool { a.target == b.target && a.metric == b.metric }
    public func hash(into hasher: inout Hasher) { hasher.combine(target); hasher.combine(metric) }
}

extension WorkoutAlert where Self == SpeedThresholdAlert {
    public static func speed(_ value: Double, unit: UnitSpeed, metric: WorkoutAlertMetric = .current) -> Self {
        SpeedThresholdAlert(target: Measurement(value: value, unit: unit), metric: metric)
    }
}

public struct SpeedRangeAlert: WorkoutAlert, @unchecked Sendable {
    public var target: ClosedRange<Measurement<UnitSpeed>>
    public var metric: WorkoutAlertMetric

    public init(target: ClosedRange<Measurement<UnitSpeed>>, metric: WorkoutAlertMetric) {
        self.target = target
        self.metric = metric
    }

    public var targetQuantityLowerBound: HKQuantity { _wkQuantidade(_wkBase(target.lowerBound), "m/s") }
    public var targetQuantityUpperBound: HKQuantity { _wkQuantidade(_wkBase(target.upperBound), "m/s") }

    public func supports(activity: HKWorkoutActivityType, location: HKWorkoutSessionLocationType) -> Bool {
        guard _WKAtividades.comVelocidade.contains(activity.rawValue) else { return false }
        return location != .indoor || metric == .average
    }

    public static func == (a: SpeedRangeAlert, b: SpeedRangeAlert) -> Bool { a.target == b.target && a.metric == b.metric }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(target.lowerBound); hasher.combine(target.upperBound); hasher.combine(metric)
    }
}

extension WorkoutAlert where Self == SpeedRangeAlert {
    public static func speed(_ range: ClosedRange<Double>, unit: UnitSpeed, metric: WorkoutAlertMetric = .current) -> Self {
        SpeedRangeAlert(target: Measurement(value: range.lowerBound, unit: unit)...Measurement(value: range.upperBound, unit: unit),
                        metric: metric)
    }
}
