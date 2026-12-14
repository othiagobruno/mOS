// mOS — overlay Swift do HealthKit: zonas de treino (anyAppleOS 27). HKWorkoutZone, HKWorkoutZoneConfiguration,
// HKWorkoutZoneDuration e HKWorkoutZoneGroup com os nomes do SDK (os públicos do .swiftinterface e os membros que o
// HealthKit exporta para os próprios apps, como unit, minimumValue, Codable e Hashable), e as extensões de
// HKHealthStore, HKWorkout, HKWorkoutActivity e HKWorkoutBuilder.
// Uma configuração com N limites crescentes tem N+1 zonas: a primeira sem mínimo, a última sem máximo (as zonas de
// frequência cardíaca do relógio). As preferências de zona moram no banco de saúde, que o mOS não tem.
import Foundation
import Dispatch

// ---------------------------------------------------------------- HKWorkoutZone

@available(macOS 27.0, *)
public struct HKWorkoutZone: Sendable, Codable, Hashable, Comparable, CustomStringConvertible {
    public let index: Int
    nonisolated(unsafe) internal let _unit: HKUnit
    internal let _minimumValue: Double   // -infinity = sem mínimo
    internal let _maximumValue: Double   // +infinity = sem máximo

    @_spi(HealthKitZones) public var unit: HKUnit { _unit }
    @_spi(HealthKitZones) public var minimumValue: Double { _minimumValue }
    @_spi(HealthKitZones) public var maximumValue: Double { _maximumValue }

    public var minimum: HKQuantity? {
        _minimumValue.isFinite ? HKQuantity(unit: _unit, doubleValue: _minimumValue) : nil
    }
    public var maximum: HKQuantity? {
        _maximumValue.isFinite ? HKQuantity(unit: _unit, doubleValue: _maximumValue) : nil
    }

    @_spi(HealthKitZones) public init(index: Int, unit: HKUnit, minimum: Double?, maximum: Double?) {
        self.index = index
        self._unit = unit
        self._minimumValue = minimum ?? -Double.infinity
        self._maximumValue = maximum ?? Double.infinity
    }

    /// a unidade é a canônica do tipo (a do HKUnit que o tipo aceita); lança errorInvalidArgument se min > max
    @_spi(HealthKitZones) public init(index: Int, quantityType: HKQuantityType, minimum: Double?, maximum: Double?) throws {
        guard let unit = _hkCanonicalUnit(quantityType) else {
            throw _hkError(3, "Unsupported quantity type for workout zones: \(_hkString(quantityType.identifier))")
        }
        if let lo = minimum, let hi = maximum, lo > hi { throw _hkError(3, "Zone minimum is greater than its maximum") }
        self.init(index: index, unit: unit, minimum: minimum, maximum: maximum)
    }

    /// zona de frequência cardíaca, em batimentos por minuto
    @_spi(HealthKitZones) public static func heartRateZone(index: Int, minimum: Double?, maximum: Double?) -> HKWorkoutZone {
        HKWorkoutZone(index: index, unit: HKUnit(from: "count/min"._bridgeToObjectiveC()), minimum: minimum, maximum: maximum)
    }

    /// a quantidade está em [mínimo, máximo)
    @_spi(HealthKitZones) public func contains(_ quantity: HKQuantity) -> Bool {
        guard quantity.is(compatibleWith: _unit) else { return false }
        let v = quantity.doubleValue(for: _unit)
        return v >= _minimumValue && v < _maximumValue
    }

    public var description: String {
        let u = _hkString(_unit.unitString)
        let lo = _minimumValue.isFinite ? "\(_minimumValue)" : "-∞"
        let hi = _maximumValue.isFinite ? "\(_maximumValue)" : "∞"
        return "HKWorkoutZone(index: \(index), [\(lo), \(hi)) \(u))"
    }

    public static func == (a: HKWorkoutZone, b: HKWorkoutZone) -> Bool {
        a.index == b.index && a._minimumValue == b._minimumValue && a._maximumValue == b._maximumValue
            && _hkString(a._unit.unitString) == _hkString(b._unit.unitString)
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(index)
        hasher.combine(_minimumValue)
        hasher.combine(_maximumValue)
        hasher.combine(_hkString(_unit.unitString))
    }
    public static func < (a: HKWorkoutZone, b: HKWorkoutZone) -> Bool {
        a._minimumValue != b._minimumValue ? a._minimumValue < b._minimumValue : a.index < b.index
    }

    private enum CodingKeys: String, CodingKey { case index, unit, minimum, maximum }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let u = try c.decode(String.self, forKey: .unit)
        self.init(index: try c.decode(Int.self, forKey: .index), unit: HKUnit(from: u._bridgeToObjectiveC()),
                  minimum: try c.decodeIfPresent(Double.self, forKey: .minimum),
                  maximum: try c.decodeIfPresent(Double.self, forKey: .maximum))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(index, forKey: .index)
        try c.encode(_hkString(_unit.unitString), forKey: .unit)
        try c.encodeIfPresent(_minimumValue.isFinite ? _minimumValue : nil, forKey: .minimum)
        try c.encodeIfPresent(_maximumValue.isFinite ? _maximumValue : nil, forKey: .maximum)
    }
}

internal func _hkString(_ s: NSString) -> String { String._unconditionallyBridgeFromObjectiveC(s) }

/// a unidade em que as zonas do tipo são guardadas: a do primeiro limite, ou a usual do tipo
internal func _hkCanonicalUnit(_ type: HKQuantityType) -> HKUnit? {
    for u in ["count/min", "W", "m/s", "km/hr", "kcal", "%", "degC", "count"] {
        let unit = HKUnit(from: u._bridgeToObjectiveC())
        if type.is(compatibleWith: unit) { return unit }
    }
    return nil
}

// ---------------------------------------------------------------- HKWorkoutZoneConfiguration

@available(macOS 27.0, *)
public struct HKWorkoutZoneConfiguration: Sendable, Codable, Hashable, CustomStringConvertible {
    public enum Source: Codable, Sendable, CustomStringConvertible {
        case system
        case user
        case app

        @_spi(HealthKitZones) public enum Value: String {
            case system
            case user
            case app
        }
        @_spi(HealthKitZones) public var stringRepresentation: String {
            switch self {
            case .system: return Value.system.rawValue
            case .user: return Value.user.rawValue
            case .app: return Value.app.rawValue
            }
        }
        @_spi(HealthKitZones) public init?(from string: String) {
            switch Value(rawValue: string) {
            case .system?: self = .system
            case .user?: self = .user
            case .app?: self = .app
            case nil: return nil
            }
        }
        public var description: String { stringRepresentation }
    }

    public let source: HKWorkoutZoneConfiguration.Source
    nonisolated(unsafe) internal let _quantityType: HKQuantityType
    public var quantityType: HKQuantityType { _quantityType }
    public let zones: [HKWorkoutZone]

    public init(quantityType: HKQuantityType, zoneBoundaries: [HKQuantity]) throws {
        try self.init(source: .app, quantityType: quantityType, zoneBoundaries: zoneBoundaries)
    }

    /// configuração própria (de app), como init(quantityType:zoneBoundaries:)
    @_spi(HealthKitZones) public static func customConfiguration(quantityType: HKQuantityType,
                                                               zoneBoundaries: [HKQuantity]) throws -> HKWorkoutZoneConfiguration {
        try HKWorkoutZoneConfiguration(source: .app, quantityType: quantityType, zoneBoundaries: zoneBoundaries)
    }

    /// limites estritamente crescentes e compatíveis com o tipo; senão errorInvalidArgument
    @_spi(HealthKitZones) public init(source: HKWorkoutZoneConfiguration.Source, quantityType: HKQuantityType,
                                      zoneBoundaries: [HKQuantity]) throws {
        guard let first = zoneBoundaries.first else { throw _hkError(3, "Workout zone boundaries must not be empty") }
        let unit = first._unit()
        guard quantityType.is(compatibleWith: unit) else {
            throw _hkError(3, "Zone boundaries are not compatible with \(_hkString(quantityType.identifier))")
        }
        var values: [Double] = []
        for q in zoneBoundaries {
            guard q.is(compatibleWith: unit) else { throw _hkError(3, "Zone boundaries must share a compatible unit") }
            let v = q.doubleValue(for: unit)
            if let last = values.last, !(v > last) { throw _hkError(3, "Zone boundaries must be strictly increasing") }
            values.append(v)
        }
        var zones: [HKWorkoutZone] = []
        zones.reserveCapacity(values.count + 1)
        for i in 0...values.count {
            zones.append(HKWorkoutZone(index: i, unit: unit, minimum: i == 0 ? nil : values[i - 1],
                                       maximum: i == values.count ? nil : values[i]))
        }
        try self.init(trustedPreSortedSource: source, quantityType: quantityType, sortedZones: zones)
    }

    /// zonas em qualquer ordem: ordena e confere que são contíguas e sem sobreposição
    @_spi(HealthKitZones) public init(source: HKWorkoutZoneConfiguration.Source, quantityType: HKQuantityType,
                                      zones: [HKWorkoutZone]) throws {
        let sorted = zones.sorted()
        for (a, b) in zip(sorted, sorted.dropFirst()) where a.maximumValue > b.minimumValue {
            throw _hkError(3, "Workout zones overlap")
        }
        try self.init(trustedPreSortedSource: source, quantityType: quantityType, sortedZones: sorted)
    }

    @_spi(HealthKitZones) public init(trustedPreSortedSource source: HKWorkoutZoneConfiguration.Source,
                                      quantityType: HKQuantityType, sortedZones: [HKWorkoutZone]) throws {
        guard !sortedZones.isEmpty else { throw _hkError(3, "A workout zone configuration needs at least one zone") }
        for z in sortedZones where !quantityType.is(compatibleWith: z.unit) {
            throw _hkError(3, "Workout zone unit is not compatible with \(_hkString(quantityType.identifier))")
        }
        self.source = source
        self._quantityType = quantityType
        self.zones = sortedZones
    }

    public static func == (lhs: HKWorkoutZoneConfiguration, rhs: HKWorkoutZoneConfiguration) -> Bool {
        lhs.source == rhs.source && lhs._quantityType.isEqual(rhs._quantityType) && lhs.zones == rhs.zones
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(source)
        hasher.combine(_hkString(_quantityType.identifier))
        hasher.combine(zones)
    }
    public var description: String {
        "HKWorkoutZoneConfiguration(\(source), \(_hkString(_quantityType.identifier)), \(zones.count) zonas)"
    }

    private enum CodingKeys: String, CodingKey { case source, quantityType, zones }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let id = try c.decode(String.self, forKey: .quantityType)
        guard let t = HKQuantityType(__mosIdentifier: HKQuantityTypeIdentifier(rawValue: id._bridgeToObjectiveC())) else {
            throw DecodingError.dataCorruptedError(forKey: .quantityType, in: c, debugDescription: "unknown quantity type \(id)")
        }
        try self.init(trustedPreSortedSource: try c.decode(Source.self, forKey: .source), quantityType: t,
                      sortedZones: try c.decode([HKWorkoutZone].self, forKey: .zones))
    }
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(source, forKey: .source)
        try c.encode(_hkString(_quantityType.identifier), forKey: .quantityType)
        try c.encode(zones, forKey: .zones)
    }
}

@available(macOS 27.0, *)
extension HKWorkoutZoneConfiguration.Source: Equatable {}
@available(macOS 27.0, *)
extension HKWorkoutZoneConfiguration.Source: Hashable {}

// ---------------------------------------------------------------- HKWorkoutZoneDuration e HKWorkoutZoneGroup

@available(macOS 27.0, *)
public struct HKWorkoutZoneDuration: Sendable, Codable, Hashable {
    public let zone: HKWorkoutZone
    public let duration: TimeInterval
    @_spi(HealthKitZones) public init(zone: HKWorkoutZone, duration: Double) {
        self.zone = zone
        self.duration = duration
    }
}

@available(macOS 27.0, *)
public struct HKWorkoutZoneGroup: Sendable, Codable, Hashable {
    public let configuration: HKWorkoutZoneConfiguration
    @_spi(HealthKitZones) public let activityUUID: UUID
    public let zoneDurations: [HKWorkoutZoneDuration]

    /// cada duração tem de ser de uma zona da configuração e não negativa
    @_spi(HealthKitZones) public init(configuration: HKWorkoutZoneConfiguration, activityUUID: UUID,
                                      zoneDurations: [HKWorkoutZoneDuration]) throws {
        for d in zoneDurations {
            guard configuration.zones.contains(d.zone) else { throw _hkError(3, "Zone duration refers to a zone outside the configuration") }
            guard d.duration >= 0 else { throw _hkError(3, "Zone durations must not be negative") }
        }
        self.configuration = configuration
        self.activityUUID = activityUUID
        self.zoneDurations = zoneDurations
    }
}

// ---------------------------------------------------------------- HKHealthStore, HKWorkout, HKWorkoutActivity

@available(macOS 27.0, *)
extension HKHealthStore {
    /// a configuração preferida (do sistema ou do usuário) mora no banco de saúde: sem ele, errorHealthDataUnavailable
    public func preferredWorkoutZoneConfiguration(for quantityType: HKQuantityType) async throws -> HKWorkoutZoneConfiguration? {
        if !HKHealthStore.isHealthDataAvailable() { throw _hkUnavailable() }
        return nil
    }
}

@available(macOS 27.0, *)
extension HKWorkout {
    /// as zonas vêm do banco de saúde junto com o treino gravado; um treino em memória não tem (nil, como na Apple)
    public var zoneGroupsByType: [HKQuantityType: HKWorkoutZoneGroup]? { nil }
    public func zoneGroup(for quantityType: HKQuantityType) -> HKWorkoutZoneGroup? { zoneGroupsByType?[quantityType] }
}

@available(macOS 27.0, *)
extension HKWorkoutActivity {
    /// como em HKWorkout: sem treino gravado no banco de saúde não há zonas
    public var zoneGroupsByType: [HKQuantityType: HKWorkoutZoneGroup]? { nil }
    public func zoneGroup(for quantityType: HKQuantityType) -> HKWorkoutZoneGroup? { zoneGroupsByType?[quantityType] }
}

// ---------------------------------------------------------------- HKWorkoutBuilder

/// as configurações próprias de cada construtor (o construtor do libSystem guarda em memória o que não vai ao banco)
internal final class _HKBuilderZones: @unchecked Sendable {
    static let shared = _HKBuilderZones()
    private let q = DispatchQueue(label: "mos.healthkit.zonas")
    private struct Entry { weak var builder: HKWorkoutBuilder?; var configs: [String: Any] }
    private var table: [ObjectIdentifier: Entry] = [:]

    func get(_ b: HKWorkoutBuilder, _ type: HKQuantityType) -> Any? {
        q.sync {
            guard let e = table[ObjectIdentifier(b)], e.builder === b else { return nil }
            return e.configs[_hkString(type.identifier)]
        }
    }
    func set(_ b: HKWorkoutBuilder, _ type: HKQuantityType, _ value: Any?) {
        q.sync {
            table = table.filter { $0.value.builder != nil }
            var e = table[ObjectIdentifier(b)].flatMap { $0.builder === b ? $0 : nil } ?? Entry(builder: b, configs: [:])
            e.configs[_hkString(type.identifier)] = value
            table[ObjectIdentifier(b)] = e
        }
    }
}

@available(macOS 27.0, *)
extension HKWorkoutBuilder {
    /// troca (ou com nil desfaz) a configuração de zonas do treino para o tipo
    public func setCustomZoneConfiguration(_ configuration: HKWorkoutZoneConfiguration?, for quantityType: HKQuantityType) async throws {
        if let c = configuration, !c.quantityType.isEqual(quantityType) {
            throw _hkError(3, "Zone configuration is for a different quantity type")
        }
        _HKBuilderZones.shared.set(self, quantityType, configuration)
    }
    /// a configuração própria do construtor; sem ela, a preferida do banco de saúde (indisponível no mOS)
    public func zoneConfiguration(for quantityType: HKQuantityType) async throws -> HKWorkoutZoneConfiguration? {
        if let c = _HKBuilderZones.shared.get(self, quantityType) as? HKWorkoutZoneConfiguration { return c }
        return try await HKHealthStore().preferredWorkoutZoneConfiguration(for: quantityType)
    }
    /// o tempo em cada zona: o construtor do libSystem não guarda amostras, então as durações começam e ficam em zero
    public func zoneGroup(for quantityType: HKQuantityType) -> HKWorkoutZoneGroup? {
        guard let c = _HKBuilderZones.shared.get(self, quantityType) as? HKWorkoutZoneConfiguration else { return nil }
        return try? HKWorkoutZoneGroup(configuration: c, activityUUID: UUID(),
                                       zoneDurations: c.zones.map { HKWorkoutZoneDuration(zone: $0, duration: 0) })
    }
}
