// mOS — overlay Swift do HealthKit (no SDK da Apple ele mora dentro do próprio framework, em
// /System/Library/Frameworks/HealthKit.framework/Versions/A/HealthKit; tools/build-swift-overlays-sdk.sh).
// Assinaturas do .swiftinterface do SDK, para os nomes mangled saírem iguais; por baixo, as classes ObjC do HealthKit do
// libSystem (userland/libsystem/healthkit_classes.c e healthkit_unit.c), declaradas em include/HealthKit_mos.h.
// O comportamento é o do HealthKit de um Mac sem banco de saúde: os objetos de dados funcionam em memória e tudo o que
// consulta ou grava no banco termina com o erro documentado HKError.errorHealthDataUnavailable (código 1).
// Este arquivo: auxiliares, os init(_:) dos tipos, as extensões das classes de amostra, as classificações, os valores
// de categoria e o HKHealthStore. As consultas async estão em HKQueryDescriptors.swift, os anexos em HKAttachment.swift
// e as zonas de treino em HKWorkoutZone.swift.
@_exported import HealthKit
import Foundation
import UniformTypeIdentifiers

// ---------------------------------------------------------------- auxiliares (o importador desta variante não faz a
// ponte NSArray/NSSet/NSString/NSDate <-> tipos Swift sozinho nas APIs ObjC)

internal let _hkErrorDomain = "com.apple.healthkit"

/// erro do domínio com.apple.healthkit (HKErrorCode): 1 = errorHealthDataUnavailable, 3 = errorInvalidArgument
internal func _hkError(_ code: Int, _ message: String) -> any Error {
    let info: [String: Any] = ["NSLocalizedDescription": message]
    return NSError(domain: _hkErrorDomain._bridgeToObjectiveC(), code: code, userInfo: info._bridgeToObjectiveC())
}
internal func _hkUnavailable() -> any Error { _hkError(1, "Health data is unavailable on this device") }

@inline(__always) internal func _hkArray<T>(_ a: NSArray?, as: T.Type = T.self) -> [T] {
    guard let a = a else { return [] }
    var r: [T] = []
    r.reserveCapacity(a.count)
    for i in 0..<a.count { r.append(a.object(at: i) as! T) }
    return r
}
@inline(__always) internal func _hkSet<T>(_ s: NSSet?, as: T.Type = T.self) -> [T] {
    guard let s = s else { return [] }
    return _hkArray(s.allObjects as NSArray, as: T.self)
}
@inline(__always) internal func _hkNSArray(_ items: [AnyObject]) -> NSArray {
    items.withUnsafeBufferPointer { b in
        NSArray(objects: UnsafePointer<AnyObject>(b.baseAddress ?? UnsafePointer(bitPattern: 8)!), count: b.count)
    }
}
@inline(__always) internal func _hkNSSet(_ items: [AnyObject]) -> NSSet {
    items.withUnsafeBufferPointer { b in
        NSSet(objects: UnsafePointer<AnyObject>(b.baseAddress ?? UnsafePointer(bitPattern: 8)!), count: b.count)
    }
}
@inline(__always) internal func _hkNumbers(_ values: [Int]) -> NSArray { _hkNSArray(values.map { NSNumber(value: $0) }) }
@inline(__always) internal func _hkInts(_ a: NSArray?) -> [Int] { _hkArray(a, as: NSNumber.self).map { $0.intValue } }
@inline(__always) internal func _hkDate(_ d: NSDate) -> Date { Date(timeIntervalSince1970: d.timeIntervalSince1970) }
@inline(__always) internal func _hkNSDate(_ d: Date) -> NSDate { NSDate(timeIntervalSince1970: d.timeIntervalSince1970) }
internal func _hkMetadata(_ m: [String: Any]?) -> NSDictionary? {
    guard let m = m else { return nil }
    return m._bridgeToObjectiveC()
}

// ---------------------------------------------------------------- HKActivitySummary

@available(iOS 26.0, watchOS 26.0, macCatalyst 26.0, macOS 26.0, visionOS 26.0, *)
extension HKActivitySummary: @unchecked Sendable {}

// ---------------------------------------------------------------- init(_:) dos tipos (as fábricas do HKObjectType)

extension HKCategoryType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    public convenience init(_ identifier: HKCategoryTypeIdentifier) { self.init(__mosIdentifier: identifier)! }
}
extension HKCharacteristicType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    public convenience init(_ identifier: HKCharacteristicTypeIdentifier) { self.init(__mosIdentifier: identifier)! }
}
@available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
extension HKClinicalType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    public convenience init(_ identifier: HKClinicalTypeIdentifier) { self.init(__mosIdentifier: identifier)! }
}
extension HKCorrelationType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    public convenience init(_ identifier: HKCorrelationTypeIdentifier) { self.init(__mosIdentifier: identifier)! }
}
extension HKDocumentType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    public convenience init(_ identifier: HKDocumentTypeIdentifier) { self.init(__mosIdentifier: identifier)! }
}
extension HKQuantityType {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    public convenience init(_ identifier: HKQuantityTypeIdentifier) { self.init(__mosIdentifier: identifier)! }
}
extension HKScoredAssessmentType {
    @available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
    public convenience init(_ identifier: HKScoredAssessmentTypeIdentifier) { self.init(__mosIdentifier: identifier)! }
}

// ---------------------------------------------------------------- HKMedicationDoseEvent

@available(iOS 26.0, watchOS 26.0, macCatalyst 26.0, macOS 26.0, visionOS 26.0, *)
extension HKMedicationDoseEvent {
    public var doseQuantity: Double? { __doseQuantity?.doubleValue }
    public var scheduledDoseQuantity: Double? { __scheduledDoseQuantity?.doubleValue }
}

// ---------------------------------------------------------------- avaliações e estado de espírito

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKGAD7Assessment {
    public convenience init(date: Date, answers: [HKGAD7Assessment.Answer], metadata: [String: Any]? = [:]) {
        self.init(__date: _hkNSDate(date), answers: _hkNumbers(answers.map { $0.rawValue }), metadata: _hkMetadata(metadata))
    }
    public var answers: [HKGAD7Assessment.Answer] {
        _hkInts(__answers).compactMap { HKGAD7Assessment.Answer(rawValue: $0) }
    }
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKPHQ9Assessment {
    public convenience init(date: Date, answers: [HKPHQ9Assessment.Answer], metadata: [String: Any]? = [:]) {
        self.init(__date: _hkNSDate(date), answers: _hkNumbers(answers.map { $0.rawValue }), metadata: _hkMetadata(metadata))
    }
    public var answers: [HKPHQ9Assessment.Answer] {
        _hkInts(__answers).compactMap { HKPHQ9Assessment.Answer(rawValue: $0) }
    }
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKStateOfMind.ValenceClassification {
    /// nil fora de -1...1, como o HKStateOfMindValenceClassificationForValence
    public init?(valence: Double) {
        guard let n = __HKStateOfMindValenceClassificationForValence(valence),
              let c = HKStateOfMind.ValenceClassification(rawValue: n.intValue) else { return nil }
        self = c
    }
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKStateOfMind {
    public var labels: [HKStateOfMind.Label] { _hkInts(__labels).compactMap { HKStateOfMind.Label(rawValue: $0) } }
    public var associations: [HKStateOfMind.Association] {
        _hkInts(__associations).compactMap { HKStateOfMind.Association(rawValue: $0) }
    }
    public convenience init(date: Date, kind: HKStateOfMind.Kind, valence: Double, labels: [HKStateOfMind.Label],
                            associations: [HKStateOfMind.Association], metadata: [String: Any]? = [:]) {
        self.init(__date: _hkNSDate(date), kind: kind, valence: valence, labels: _hkNumbers(labels.map { $0.rawValue }),
                  associations: _hkNumbers(associations.map { $0.rawValue }), metadata: _hkMetadata(metadata))
    }
}

// ---------------------------------------------------------------- classificações

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKAppleSleepingBreathingDisturbancesClassification {
    public init?(classifying appleSleepingBreathingDisturbances: HKQuantity) {
        guard let n = __HKAppleSleepingBreathingDisturbancesClassificationForQuantity(appleSleepingBreathingDisturbances),
              let c = HKAppleSleepingBreathingDisturbancesClassification(rawValue: n.intValue) else { return nil }
        self = c
    }
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKAppleSleepingBreathingDisturbancesClassification: CaseIterable {
    public static var allCases: [HKAppleSleepingBreathingDisturbancesClassification] { [.notElevated, .elevated] }
}

@available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
extension HKAppleWalkingSteadinessClassification {
    /// lança o erro do HKAppleWalkingSteadinessClassificationForQuantity (no macOS, "não suportado")
    public init(for appleWalkingSteadiness: HKQuantity) throws {
        var out = HKAppleWalkingSteadinessClassification.ok
        var err: NSError? = nil
        guard __HKAppleWalkingSteadinessClassificationForQuantity(appleWalkingSteadiness, &out, &err) else {
            throw err.map { $0 as any Error } ?? _hkError(3, "Invalid walking steadiness quantity")
        }
        self = out
    }
    public var minimum: HKQuantity { __HKAppleWalkingSteadinessMinimumQuantityForClassification(self) }
    public var maximum: HKQuantity { __HKAppleWalkingSteadinessMaximumQuantityForClassification(self) }
}

@available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
extension HKAppleWalkingSteadinessClassification: CaseIterable {
    public static var allCases: [HKAppleWalkingSteadinessClassification] { [.ok, .low, .veryLow] }
}

// ---------------------------------------------------------------- valores de categoria

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
public protocol HKCategoryValuePredicateProviding: Hashable, RawRepresentable {}

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValuePredicateProviding where Self.RawValue == Int {
    public static func predicateForSamples(_ operatorType: NSComparisonPredicate.Operator, value: Self) -> NSPredicate {
        HKQuery.predicateForCategorySamples(with: operatorType, value: value.rawValue)
    }
    public static func predicateForSamples(equalTo values: Set<Self>) -> NSPredicate {
        HKQuery.__predicateForCategorySamplesEqual(toValues: _hkNSSet(values.map { NSNumber(value: $0.rawValue) }))
    }
}

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValue: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueAppetiteChanges: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueAppleStandHour: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueAppleWalkingSteadinessEvent: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueCervicalMucusQuality: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueContraceptive: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueEnvironmentalAudioExposureEvent: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueHeadphoneAudioExposureEvent: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueLowCardioFitnessEvent: HKCategoryValuePredicateProviding {}
@available(macOS, introduced: 13.0, deprecated: 15.0, renamed: "HKCategoryValueVaginalBleeding")
extension HKCategoryValueMenstrualFlow: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueOvulationTestResult: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValuePregnancyTestResult: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValuePresence: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueProgesteroneTestResult: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueSeverity: HKCategoryValuePredicateProviding {}
@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueSleepAnalysis: HKCategoryValuePredicateProviding {}
@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKCategoryValueVaginalBleeding: HKCategoryValuePredicateProviding {}
@available(macOS 27.0, *)
extension HKCategoryValueMenopausalState: HKCategoryValuePredicateProviding {}

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKCategoryValueSleepAnalysis {
    /// os valores "dormindo" (sem especificar, núcleo, profundo, REM), do HKCategoryValueSleepAnalysisAsleepValues
    public static var allAsleepValues: Set<HKCategoryValueSleepAnalysis> {
        Set(_hkSet(__HKCategoryValueSleepAnalysisAsleepValues(), as: NSNumber.self).compactMap {
            HKCategoryValueSleepAnalysis(rawValue: $0.intValue)
        })
    }
}

// ---------------------------------------------------------------- HKHealthStore

extension HKHealthStore {
    @available(iOS 15.0, watchOS 8.0, macCatalyst 15.0, macOS 13.0, *)
    public func requestAuthorization(toShare typesToShare: Set<HKSampleType>, read typesToRead: Set<HKObjectType>) async throws {
        let share = _hkNSSet(Array(typesToShare)), read = _hkNSSet(Array(typesToRead))
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<Void, any Error>) in
            self.__requestAuthorization(toShareTypes: share, readTypes: read) { ok, error in
                if ok { k.resume() } else { k.resume(throwing: error.map { $0 as any Error } ?? _hkUnavailable()) }
            }
        }
    }
}

extension HKHealthStore {
    /// a data mais antiga autorizada por tipo (o -getEarliestAuthorizedSampleDateForTypes:completion: do libSystem)
    @available(iOS 27.0, watchOS 27.0, macCatalyst 27.0, macOS 27.0, visionOS 27.0, *)
    public func earliestAuthorizedSampleDate(for types: Set<HKObjectType>) async throws -> [HKObjectType: Date] {
        let set = _hkNSSet(Array(types))
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<[HKObjectType: Date], any Error>) in
            self.__getEarliestAuthorizedSampleDate(forTypes: set) { dates, error in
                guard let dates = dates else {
                    k.resume(throwing: error.map { $0 as any Error } ?? _hkUnavailable())
                    return
                }
                var r: [HKObjectType: Date] = [:]
                for key in _hkArray(dates.allKeys as NSArray, as: HKObjectType.self) {
                    if let d = dates.object(forKey: key) as? NSDate { r[key] = _hkDate(d) }
                }
                k.resume(returning: r)
            }
        }
    }
}
