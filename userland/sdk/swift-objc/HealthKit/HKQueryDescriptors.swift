// mOS — overlay Swift do HealthKit: os descritores de consulta async (iOS 15.4+/macOS 13+), HKSamplePredicate e os
// protocolos HKAsyncQuery/HKAsyncSequenceQuery, com as assinaturas do .swiftinterface do SDK. Cada descritor monta a
// consulta ObjC correspondente do libSystem (HKSampleQuery, HKAnchoredObjectQuery, HKStatisticsCollectionQuery...),
// executa no HKHealthStore e entrega o resultado por async/await ou por AsyncSequence. Sem banco de saúde, o libSystem
// termina a consulta com HKError.errorHealthDataUnavailable, que chega aqui como erro lançado.
import Foundation
import Dispatch

// ---------------------------------------------------------------- canal entre o bloco da consulta e o iterador async

/// fila de itens que o bloco de resultado da consulta ObjC preenche (em qualquer thread) e o iterador consome
internal final class _HKChannel<T>: @unchecked Sendable {
    private let q = DispatchQueue(label: "mos.healthkit.canal")
    private var items: [T] = []
    private var head = 0
    private var finished = false
    private var failure: (any Error)? = nil
    private var waiter: CheckedContinuation<Void, Never>? = nil

    internal init() {}

    internal func send(_ x: T) {
        let w: CheckedContinuation<Void, Never>? = q.sync {
            if finished { return nil }
            items.append(x)
            let w = waiter
            waiter = nil
            return w
        }
        w?.resume()
    }
    internal func send(contentsOf xs: [T]) {
        if xs.isEmpty { return }
        let w: CheckedContinuation<Void, Never>? = q.sync {
            if finished { return nil }
            items.append(contentsOf: xs)
            let w = waiter
            waiter = nil
            return w
        }
        w?.resume()
    }
    /// fim da sequência; com erro, o próximo receive lança (depois de entregar o que já chegou)
    internal func finish(_ error: (any Error)? = nil) {
        let w: CheckedContinuation<Void, Never>? = q.sync {
            if finished { return nil }
            finished = true
            failure = error
            let w = waiter
            waiter = nil
            return w
        }
        w?.resume()
    }
    /// um item já disponível, sem esperar
    internal func tryReceive() -> T? {
        q.sync {
            guard head < items.count else { return nil }
            let x = items[head]
            head += 1
            if head > 64 && head * 2 > items.count { items.removeFirst(head); head = 0 }
            return x
        }
    }
    /// espera haver item ou fim; lança o erro da consulta quando não há mais itens
    internal func waitForData() async throws {
        while true {
            let state: Int = q.sync { head < items.count ? 1 : (finished ? 2 : 0) }
            if state == 1 { return }
            if state == 2 {
                let e: (any Error)? = q.sync { let e = failure; failure = nil; return e }
                if let e = e { throw e }
                return
            }
            await withCheckedContinuation { (k: CheckedContinuation<Void, Never>) in
                let ready: Bool = q.sync {
                    if head < items.count || finished { return true }
                    waiter = k
                    return false
                }
                if ready { k.resume() }
            }
        }
    }
    /// o próximo item; nil no fim
    internal func receive() async throws -> T? {
        try await waitForData()
        return tryReceive()
    }
    /// tudo o que já chegou (pelo menos um item); nil no fim
    internal func receiveBatch() async throws -> [T]? {
        try await waitForData()
        let r: [T] = q.sync {
            let r = Array(items[head...])
            items.removeAll()
            head = 0
            return r
        }
        return r.isEmpty ? nil : r
    }
}

/// a consulta ObjC em andamento de um iterador: começa no primeiro next() e para quando o iterador some
internal final class _HKQuerySession<T>: @unchecked Sendable {
    internal let channel = _HKChannel<T>()
    private let store: HKHealthStore
    private let make: (_HKChannel<T>) -> HKQuery
    private var query: HKQuery? = nil

    internal init(store: HKHealthStore, make: @escaping (_HKChannel<T>) -> HKQuery) {
        self.store = store
        self.make = make
    }
    internal func startIfNeeded() {
        if query != nil { return }
        let qy = make(channel)
        query = qy
        store.execute(qy)
    }
    deinit {
        if let qy = query { store.stop(qy) }
        channel.finish(nil)
    }
}

@inline(__always) internal func _hkThrowing(_ e: NSError?) -> any Error { e.map { $0 as any Error } ?? _hkUnavailable() }
internal func _hkDescriptors<S>(_ predicates: [HKSamplePredicate<S>]) -> NSArray {
    _hkNSArray(predicates.map { HKQueryDescriptor(sampleType: $0.sampleType, predicate: $0.nsPredicate) })
}
internal let _hkNoLimit = 0   // HKObjectQueryNoLimit

// ---------------------------------------------------------------- protocolos

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public protocol HKAsyncQuery {
    associatedtype Output
    func result(for healthStore: HKHealthStore) async throws -> Self.Output
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public protocol HKAsyncSequenceQuery {
    associatedtype Sequence: AsyncSequence
    func results(for healthStore: HKHealthStore) -> Self.Sequence
}

// ---------------------------------------------------------------- HKSamplePredicate

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKSamplePredicate<Sample>: Equatable, Hashable, Sendable where Sample: HKSample {
    nonisolated(unsafe) public let sampleType: HKSampleType
    nonisolated(unsafe) public let nsPredicate: NSPredicate?

    @usableFromInline internal init(_sampleType: HKSampleType, predicate: NSPredicate?) {
        self.sampleType = _sampleType
        self.nsPredicate = predicate
    }

    public static func audiogram(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKAudiogramSample> {
        .init(_sampleType: HKObjectType.audiogramSampleType(), predicate: predicate)
    }
    public static func categorySample(type categoryType: HKCategoryType, predicate: NSPredicate? = nil) -> HKSamplePredicate<HKCategorySample> {
        .init(_sampleType: categoryType, predicate: predicate)
    }
    @available(watchOS, unavailable)
    public static func clinicalRecord(type clinicalType: HKClinicalType, predicate: NSPredicate? = nil) -> HKSamplePredicate<HKClinicalRecord> {
        .init(_sampleType: clinicalType, predicate: predicate)
    }
    public static func correlation(type correlationType: HKCorrelationType, predicate: NSPredicate? = nil) -> HKSamplePredicate<HKCorrelation> {
        .init(_sampleType: correlationType, predicate: predicate)
    }
    public static func electrocardiogram(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKElectrocardiogram> {
        .init(_sampleType: HKObjectType.electrocardiogramType(), predicate: predicate)
    }
    public static func heartbeatSeries(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKHeartbeatSeriesSample> {
        .init(_sampleType: HKSeriesType.heartbeat(), predicate: predicate)
    }
    public static func quantitySample(type quantityType: HKQuantityType, predicate: NSPredicate? = nil) -> HKSamplePredicate<HKQuantitySample> {
        .init(_sampleType: quantityType, predicate: predicate)
    }
    public static func sample(type sampleType: HKSampleType, predicate: NSPredicate? = nil) -> HKSamplePredicate<HKSample> {
        .init(_sampleType: sampleType, predicate: predicate)
    }
    public static func workout(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKWorkout> {
        .init(_sampleType: HKObjectType.workoutType(), predicate: predicate)
    }
    public static func workoutRoute(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKWorkoutRoute> {
        .init(_sampleType: HKSeriesType.workoutRoute(), predicate: predicate)
    }

    public static func == (a: HKSamplePredicate<Sample>, b: HKSamplePredicate<Sample>) -> Bool {
        guard a.sampleType.isEqual(b.sampleType) else { return false }
        switch (a.nsPredicate, b.nsPredicate) {
        case (nil, nil): return true
        case let (x?, y?): return x.isEqual(y)
        default: return false
        }
    }
    public func hash(into hasher: inout Hasher) {
        hasher.combine(sampleType.hash)
        hasher.combine(nsPredicate?.hash ?? 0)
    }
}

@available(iOS 16.0, watchOS 9.0, macCatalyst 16.0, macOS 13.0, *)
extension HKSamplePredicate {
    public static func visionPrescription(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKVisionPrescription> {
        .init(_sampleType: HKObjectType.visionPrescriptionType(), predicate: predicate)
    }
}
@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKSamplePredicate {
    public static func gad7Assessment(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKGAD7Assessment> {
        .init(_sampleType: HKScoredAssessmentType(.GAD7), predicate: predicate)
    }
}
@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKSamplePredicate {
    public static func phq9Assessment(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKPHQ9Assessment> {
        .init(_sampleType: HKScoredAssessmentType(.PHQ9), predicate: predicate)
    }
}
@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, visionOS 2.0, *)
extension HKSamplePredicate {
    public static func stateOfMind(_ predicate: NSPredicate? = nil) -> HKSamplePredicate<HKStateOfMind> {
        .init(_sampleType: HKObjectType.stateOfMindType(), predicate: predicate)
    }
}

// ---------------------------------------------------------------- HKActivitySummaryQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKActivitySummaryQueryDescriptor {
    public var predicate: NSPredicate?
    public init(predicate: NSPredicate?) { self.predicate = predicate }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKActivitySummaryQueryDescriptor: HKAsyncQuery {
    public func result(for healthStore: HKHealthStore) async throws -> [HKActivitySummary] {
        let p = predicate
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<[HKActivitySummary], any Error>) in
            let qy = HKActivitySummaryQuery(predicate: p) { _, list, error in
                if let list = list { k.resume(returning: _hkArray(list)) } else { k.resume(throwing: _hkThrowing(error)) }
            }
            healthStore.execute(qy)
        }
    }
    public typealias Output = [HKActivitySummary]
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKActivitySummaryQueryDescriptor: HKAsyncSequenceQuery {
    public struct Results: AsyncSequence {
        public typealias Element = [HKActivitySummary]
        internal let store: HKHealthStore
        internal let descriptor: HKActivitySummaryQueryDescriptor

        public struct Iterator: AsyncIteratorProtocol {
            internal let session: _HKQuerySession<[HKActivitySummary]>
            public mutating func next() async throws -> HKActivitySummaryQueryDescriptor.Results.Element? {
                session.startIfNeeded()
                return try await session.channel.receive()
            }
            public typealias Element = HKActivitySummaryQueryDescriptor.Results.Element
        }
        public func makeAsyncIterator() -> HKActivitySummaryQueryDescriptor.Results.Iterator {
            let p = descriptor.predicate
            return Iterator(session: _HKQuerySession(store: store) { ch in
                let qy = HKActivitySummaryQuery(predicate: p) { _, list, error in
                    if let list = list { ch.send(_hkArray(list)) } else { ch.finish(_hkThrowing(error)) }
                }
                // com updateHandler a consulta continua viva e entrega as atualizações
                qy.updateHandler = { _, list, error in
                    if let list = list { ch.send(_hkArray(list)) } else { ch.finish(_hkThrowing(error)) }
                }
                return qy
            })
        }
        public typealias AsyncIterator = HKActivitySummaryQueryDescriptor.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKActivitySummaryQueryDescriptor.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKActivitySummaryQueryDescriptor.Results
}

// ---------------------------------------------------------------- HKAnchoredObjectQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKAnchoredObjectQueryDescriptor<Sample>: Sendable where Sample: HKSample {
    internal var _predicates: [HKSamplePredicate<Sample>]
    public var predicates: [HKSamplePredicate<Sample>] {
        get { _predicates }
        set { _predicates = newValue }
    }
    nonisolated(unsafe) public var anchor: HKQueryAnchor?
    public var limit: Int?

    public struct Result {
        public let addedSamples: [Sample]
        public let deletedObjects: [HKDeletedObject]
        public let newAnchor: HKQueryAnchor
        internal init(addedSamples: [Sample], deletedObjects: [HKDeletedObject], newAnchor: HKQueryAnchor) {
            self.addedSamples = addedSamples
            self.deletedObjects = deletedObjects
            self.newAnchor = newAnchor
        }
    }

    public init(predicates: [HKSamplePredicate<Sample>], anchor: HKQueryAnchor?, limit: Int? = nil) {
        self._predicates = predicates
        self.anchor = anchor
        self.limit = limit
    }

    internal func _query(_ deliver: @escaping (Result?, NSError?) -> Void) -> HKAnchoredObjectQuery {
        let handler: (HKAnchoredObjectQuery, NSArray?, NSArray?, HKQueryAnchor?, NSError?) -> Void = { _, added, deleted, anchor, error in
            if let anchor = anchor, error == nil {
                deliver(Result(addedSamples: _hkArray(added), deletedObjects: _hkArray(deleted), newAnchor: anchor), nil)
            } else {
                deliver(nil, error)
            }
        }
        return HKAnchoredObjectQuery(queryDescriptors: _hkDescriptors(_predicates), anchor: anchor,
                                     limit: limit ?? _hkNoLimit, resultsHandler: handler)
    }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKAnchoredObjectQueryDescriptor: HKAsyncQuery {
    public func result(for healthStore: HKHealthStore) async throws -> HKAnchoredObjectQueryDescriptor<Sample>.Result {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<Result, any Error>) in
            let qy = _query { r, error in
                if let r = r { k.resume(returning: r) } else { k.resume(throwing: _hkThrowing(error)) }
            }
            healthStore.execute(qy)
        }
    }
    public typealias Output = HKAnchoredObjectQueryDescriptor<Sample>.Result
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKAnchoredObjectQueryDescriptor: HKAsyncSequenceQuery {
    public struct Results: AsyncSequence {
        public typealias Element = HKAnchoredObjectQueryDescriptor<Sample>.Result
        internal let store: HKHealthStore
        internal let descriptor: HKAnchoredObjectQueryDescriptor<Sample>

        public struct Iterator: AsyncIteratorProtocol {
            internal let session: _HKQuerySession<HKAnchoredObjectQueryDescriptor<Sample>.Result>
            public mutating func next() async throws -> HKAnchoredObjectQueryDescriptor<Sample>.Results.Element? {
                session.startIfNeeded()
                return try await session.channel.receive()
            }
            public typealias Element = HKAnchoredObjectQueryDescriptor<Sample>.Results.Element
        }
        public func makeAsyncIterator() -> HKAnchoredObjectQueryDescriptor<Sample>.Results.Iterator {
            let d = descriptor
            return Iterator(session: _HKQuerySession(store: store) { ch in
                let deliver: (Result?, NSError?) -> Void = { r, error in
                    if let r = r { ch.send(r) } else { ch.finish(_hkThrowing(error)) }
                }
                let qy = d._query(deliver)
                qy.updateHandler = { _, added, deleted, anchor, error in
                    if let anchor = anchor, error == nil {
                        ch.send(Result(addedSamples: _hkArray(added), deletedObjects: _hkArray(deleted), newAnchor: anchor))
                    } else {
                        ch.finish(_hkThrowing(error))
                    }
                }
                return qy
            })
        }
        public typealias AsyncIterator = HKAnchoredObjectQueryDescriptor<Sample>.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKAnchoredObjectQueryDescriptor<Sample>.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKAnchoredObjectQueryDescriptor<Sample>.Results
}

// ---------------------------------------------------------------- HKElectrocardiogramQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKElectrocardiogramQueryDescriptor {
    public var electrocardiogram: HKElectrocardiogram
    public init(_ electrocardiogram: HKElectrocardiogram) { self.electrocardiogram = electrocardiogram }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKElectrocardiogramQueryDescriptor: HKAsyncSequenceQuery {
    public struct Results: AsyncSequence {
        public typealias Element = HKElectrocardiogram.VoltageMeasurement
        internal let store: HKHealthStore
        internal let descriptor: HKElectrocardiogramQueryDescriptor

        public struct Iterator: AsyncIteratorProtocol {
            internal let session: _HKQuerySession<HKElectrocardiogram.VoltageMeasurement>

            @inlinable public mutating func next() async throws -> HKElectrocardiogramQueryDescriptor.Results.Element? {
                guard let next = nextMeasurement() else {
                    try await awaitMeasurementEnumerator()
                    return nextMeasurement()
                }
                return next
            }
            /// a medida que já chegou do HKElectrocardiogramQuery, se houver
            @usableFromInline internal func nextMeasurement() -> HKElectrocardiogram.VoltageMeasurement? {
                session.channel.tryReceive()
            }
            /// começa a consulta (na primeira vez) e espera a próxima medida ou o fim
            @usableFromInline internal mutating func awaitMeasurementEnumerator() async throws {
                session.startIfNeeded()
                try await session.channel.waitForData()
            }
            public typealias Element = HKElectrocardiogramQueryDescriptor.Results.Element
        }
        public func makeAsyncIterator() -> HKElectrocardiogramQueryDescriptor.Results.Iterator {
            let ecg = descriptor.electrocardiogram
            return Iterator(session: _HKQuerySession(store: store) { ch in
                HKElectrocardiogramQuery(electrocardiogram: ecg) { _, m, done, error in
                    if let error = error { ch.finish(error); return }
                    if let m = m { ch.send(m) }
                    if done { ch.finish(nil) }
                }
            })
        }
        public typealias AsyncIterator = HKElectrocardiogramQueryDescriptor.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKElectrocardiogramQueryDescriptor.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKElectrocardiogramQueryDescriptor.Results
}

// ---------------------------------------------------------------- HKHeartbeatSeriesQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKHeartbeatSeriesQueryDescriptor {
    public var sample: HKHeartbeatSeriesSample
    public init(_ sample: HKHeartbeatSeriesSample) { self.sample = sample }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKHeartbeatSeriesQueryDescriptor: HKAsyncSequenceQuery {
    public struct Heartbeat: Equatable, Hashable {
        public let timeIntervalSinceStart: TimeInterval
        public let precededByGap: Bool
        @usableFromInline internal init(timeIntervalSinceStart: TimeInterval, precededByGap: Bool) {
            self.timeIntervalSinceStart = timeIntervalSinceStart
            self.precededByGap = precededByGap
        }
    }

    public struct Results: AsyncSequence {
        public typealias Element = HKHeartbeatSeriesQueryDescriptor.Heartbeat
        internal let store: HKHealthStore
        internal let descriptor: HKHeartbeatSeriesQueryDescriptor

        public struct Iterator: AsyncIteratorProtocol {
            @usableFromInline internal var heartbeatIterator: HKHeartbeatSeriesQueryDescriptor.Results.HeartbeatIterator?
            internal let session: _HKQuerySession<HKHeartbeatSeriesQueryDescriptor.Heartbeat>

            internal init(session: _HKQuerySession<HKHeartbeatSeriesQueryDescriptor.Heartbeat>) {
                self.session = session
                self.heartbeatIterator = nil
            }
            /// o próximo lote de batimentos que o HKHeartbeatSeriesQuery entregou; nil no fim da série
            @usableFromInline internal mutating func nextHeartbeatIterator() async throws -> HKHeartbeatSeriesQueryDescriptor.Results.HeartbeatIterator? {
                session.startIfNeeded()
                guard let batch = try await session.channel.receiveBatch() else { return nil }
                return HeartbeatIterator(batch)
            }
            @inlinable public mutating func next() async throws -> HKHeartbeatSeriesQueryDescriptor.Results.Element? {
                guard let next = heartbeatIterator?.next() else {
                    heartbeatIterator = try await nextHeartbeatIterator()
                    return heartbeatIterator?.next()
                }
                return next
            }
            public typealias Element = HKHeartbeatSeriesQueryDescriptor.Results.Element
        }
        public func makeAsyncIterator() -> HKHeartbeatSeriesQueryDescriptor.Results.Iterator {
            let s = descriptor.sample
            return Iterator(session: _HKQuerySession(store: store) { ch in
                HKHeartbeatSeriesQuery(heartbeatSeries: s) { _, t, gap, done, error in
                    if let error = error { ch.finish(error); return }
                    // o último aviso (done) não traz batimento quando a série está vazia
                    if !done || s.count > 0 { ch.send(Heartbeat(timeIntervalSinceStart: t, precededByGap: gap)) }
                    if done { ch.finish(nil) }
                }
            })
        }

        @usableFromInline internal struct HeartbeatIterator: IteratorProtocol {
            internal var base: IndexingIterator<[HKHeartbeatSeriesQueryDescriptor.Heartbeat]>
            internal init(_ beats: [HKHeartbeatSeriesQueryDescriptor.Heartbeat]) { base = beats.makeIterator() }
            @usableFromInline internal mutating func next() -> HKHeartbeatSeriesQueryDescriptor.Heartbeat? { base.next() }
            @usableFromInline internal typealias Element = HKHeartbeatSeriesQueryDescriptor.Heartbeat
        }
        public typealias AsyncIterator = HKHeartbeatSeriesQueryDescriptor.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKHeartbeatSeriesQueryDescriptor.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKHeartbeatSeriesQueryDescriptor.Results
}

// ---------------------------------------------------------------- HKQuantitySeriesSampleQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKQuantitySeriesSampleQueryDescriptor {
    public var predicate: HKSamplePredicate<HKQuantitySample>

    public struct Options: OptionSet, Sendable {
        public static let includeSample = HKQuantitySeriesSampleQueryDescriptor.Options(rawValue: 1 << 0)
        public static let orderByQuantitySampleStartDate = HKQuantitySeriesSampleQueryDescriptor.Options(rawValue: 1 << 1)
        public let rawValue: Int
        public init(rawValue: Int) { self.rawValue = rawValue }
        public typealias ArrayLiteralElement = HKQuantitySeriesSampleQueryDescriptor.Options
        public typealias Element = HKQuantitySeriesSampleQueryDescriptor.Options
        public typealias RawValue = Int
    }
    public var options: HKQuantitySeriesSampleQueryDescriptor.Options

    public init(predicate: HKSamplePredicate<HKQuantitySample>, options: HKQuantitySeriesSampleQueryDescriptor.Options = []) {
        self.predicate = predicate
        self.options = options
    }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKQuantitySeriesSampleQueryDescriptor: HKAsyncSequenceQuery {
    public struct Result: Equatable, Hashable, @unchecked Sendable {
        public let quantity: HKQuantity
        public let dateInterval: DateInterval
        public let sample: HKQuantitySample?
        @usableFromInline internal init(quantity: HKQuantity, dateInterval: DateInterval, sample: HKQuantitySample?) {
            self.quantity = quantity
            self.dateInterval = dateInterval
            self.sample = sample
        }
        public static func == (a: HKQuantitySeriesSampleQueryDescriptor.Result, b: HKQuantitySeriesSampleQueryDescriptor.Result) -> Bool {
            guard a.quantity.isEqual(b.quantity), a.dateInterval == b.dateInterval else { return false }
            switch (a.sample, b.sample) {
            case (nil, nil): return true
            case let (x?, y?): return x.isEqual(y)
            default: return false
            }
        }
        public func hash(into hasher: inout Hasher) {
            hasher.combine(quantity.hash)
            hasher.combine(dateInterval)
            hasher.combine(sample?.hash ?? 0)
        }
    }

    public struct Results: AsyncSequence {
        public typealias Element = HKQuantitySeriesSampleQueryDescriptor.Result
        internal let store: HKHealthStore
        internal let descriptor: HKQuantitySeriesSampleQueryDescriptor

        public struct Iterator: AsyncIteratorProtocol {
            @usableFromInline internal var resultIterator: Array<HKQuantitySeriesSampleQueryDescriptor.Result>.Iterator?
            internal let session: _HKQuerySession<HKQuantitySeriesSampleQueryDescriptor.Result>

            internal init(session: _HKQuerySession<HKQuantitySeriesSampleQueryDescriptor.Result>) {
                self.session = session
                self.resultIterator = nil
            }
            @inlinable public mutating func next() async throws -> HKQuantitySeriesSampleQueryDescriptor.Results.Element? {
                guard let next = resultIterator?.next() else {
                    resultIterator = try await nextResultIterator()
                    return resultIterator?.next()
                }
                return next
            }
            /// o próximo lote de quantidades do HKQuantitySeriesSampleQuery; nil no fim
            @usableFromInline internal mutating func nextResultIterator() async throws -> Array<HKQuantitySeriesSampleQueryDescriptor.Result>.Iterator? {
                session.startIfNeeded()
                guard let batch = try await session.channel.receiveBatch() else { return nil }
                return batch.makeIterator()
            }
            public typealias Element = HKQuantitySeriesSampleQueryDescriptor.Results.Element
        }
        public func makeAsyncIterator() -> HKQuantitySeriesSampleQueryDescriptor.Results.Iterator {
            let d = descriptor
            return Iterator(session: _HKQuerySession(store: store) { ch in
                let type = d.predicate.sampleType as! HKQuantityType
                let qy = HKQuantitySeriesSampleQuery(quantityType: type, predicate: d.predicate.nsPredicate) { _, q, di, s, done, error in
                    if let error = error { ch.finish(error); return }
                    if let q = q, let di = di {
                        ch.send(Result(quantity: q, dateInterval: DateInterval(start: _hkDate(di.startDate), end: _hkDate(di.endDate)),
                                       sample: d.options.contains(.includeSample) ? s : nil))
                    }
                    if done { ch.finish(nil) }
                }
                qy.includeSample = d.options.contains(.includeSample)
                qy.orderByQuantitySampleStartDate = d.options.contains(.orderByQuantitySampleStartDate)
                return qy
            })
        }
        public typealias AsyncIterator = HKQuantitySeriesSampleQueryDescriptor.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKQuantitySeriesSampleQueryDescriptor.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKQuantitySeriesSampleQueryDescriptor.Results
}

// ---------------------------------------------------------------- HKSampleQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKSampleQueryDescriptor<Sample>: Sendable where Sample: HKSample {
    internal var _predicates: [HKSamplePredicate<Sample>]
    public var predicates: [HKSamplePredicate<Sample>] {
        get { _predicates }
        set { _predicates = newValue }
    }
    nonisolated(unsafe) public var sortDescriptors: [SortDescriptor<Sample>]
    public var limit: Int?

    public init(predicates: [HKSamplePredicate<Sample>], sortDescriptors: [SortDescriptor<Sample>], limit: Int? = nil) {
        self._predicates = predicates
        self.sortDescriptors = sortDescriptors
        self.limit = limit
    }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKSampleQueryDescriptor: HKAsyncQuery {
    /// a ordenação vem dos SortDescriptor do Swift: com ela a consulta busca tudo, ordena e só então aplica o limite
    public func result(for healthStore: HKHealthStore) async throws -> [Sample] {
        let sorts = sortDescriptors
        let lim = limit
        let fetchLimit = sorts.isEmpty ? (lim ?? _hkNoLimit) : _hkNoLimit
        let descs = _hkDescriptors(_predicates)
        let raw: [Sample] = try await withCheckedThrowingContinuation { (k: CheckedContinuation<[Sample], any Error>) in
            let qy = HKSampleQuery(queryDescriptors: descs, limit: fetchLimit) { _, list, error in
                if let list = list { k.resume(returning: _hkArray(list)) } else { k.resume(throwing: _hkThrowing(error)) }
            }
            healthStore.execute(qy)
        }
        if sorts.isEmpty { return raw }
        let sorted = raw.sorted(using: sorts)
        if let lim = lim, lim > 0, sorted.count > lim { return Array(sorted.prefix(lim)) }
        return sorted
    }
    public typealias Output = [Sample]
}

// ---------------------------------------------------------------- HKSourceQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKSourceQueryDescriptor<Sample> where Sample: HKSample {
    public var predicate: HKSamplePredicate<Sample>
    public init(predicate: HKSamplePredicate<Sample>) { self.predicate = predicate }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKSourceQueryDescriptor: HKAsyncQuery {
    public func result(for healthStore: HKHealthStore) async throws -> [HKSource] {
        let p = predicate
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<[HKSource], any Error>) in
            let qy = HKSourceQuery(sampleType: p.sampleType, samplePredicate: p.nsPredicate) { _, set, error in
                if let set = set { k.resume(returning: _hkSet(set)) } else { k.resume(throwing: _hkThrowing(error)) }
            }
            healthStore.execute(qy)
        }
    }
    public typealias Output = [HKSource]
}

// ---------------------------------------------------------------- HKStatisticsCollectionQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKStatisticsCollectionQueryDescriptor {
    public var predicate: HKSamplePredicate<HKQuantitySample>
    public var options: HKStatisticsOptions
    public var anchorDate: Date
    public var intervalComponents: DateComponents

    public init(predicate: HKSamplePredicate<HKQuantitySample>, options: HKStatisticsOptions, anchorDate: Date,
                intervalComponents: DateComponents) {
        self.predicate = predicate
        self.options = options
        self.anchorDate = anchorDate
        self.intervalComponents = intervalComponents
    }

    internal func _query() -> HKStatisticsCollectionQuery {
        HKStatisticsCollectionQuery(quantityType: predicate.sampleType as! HKQuantityType,
                                    quantitySamplePredicate: predicate.nsPredicate, options: options,
                                    anchorDate: _hkNSDate(anchorDate), intervalComponents: intervalComponents._bridgeToObjectiveC())
    }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKStatisticsCollectionQueryDescriptor: HKAsyncQuery {
    public func result(for healthStore: HKHealthStore) async throws -> HKStatisticsCollection {
        let qy = _query()
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<HKStatisticsCollection, any Error>) in
            qy.initialResultsHandler = { _, c, error in
                if let c = c { k.resume(returning: c) } else { k.resume(throwing: _hkThrowing(error)) }
            }
            healthStore.execute(qy)
        }
    }
    public typealias Output = HKStatisticsCollection
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKStatisticsCollectionQueryDescriptor: HKAsyncSequenceQuery {
    public struct Result: @unchecked Sendable {
        public let statisticsCollection: HKStatisticsCollection
        public let updatedStatistics: [HKStatistics]?
        internal init(statisticsCollection: HKStatisticsCollection, updatedStatistics: [HKStatistics]?) {
            self.statisticsCollection = statisticsCollection
            self.updatedStatistics = updatedStatistics
        }
    }

    public struct Results: AsyncSequence {
        public typealias Element = HKStatisticsCollectionQueryDescriptor.Result
        internal let store: HKHealthStore
        internal let descriptor: HKStatisticsCollectionQueryDescriptor

        public struct Iterator: AsyncIteratorProtocol {
            internal let session: _HKQuerySession<HKStatisticsCollectionQueryDescriptor.Result>
            public mutating func next() async throws -> HKStatisticsCollectionQueryDescriptor.Results.Element? {
                session.startIfNeeded()
                return try await session.channel.receive()
            }
            public typealias Element = HKStatisticsCollectionQueryDescriptor.Results.Element
        }
        public func makeAsyncIterator() -> HKStatisticsCollectionQueryDescriptor.Results.Iterator {
            let d = descriptor
            return Iterator(session: _HKQuerySession(store: store) { ch in
                let qy = d._query()
                qy.initialResultsHandler = { _, c, error in
                    if let c = c { ch.send(Result(statisticsCollection: c, updatedStatistics: nil)) } else { ch.finish(_hkThrowing(error)) }
                }
                qy.statisticsUpdateHandler = { _, s, c, error in
                    if let c = c { ch.send(Result(statisticsCollection: c, updatedStatistics: s.map { [$0] })) } else { ch.finish(_hkThrowing(error)) }
                }
                return qy
            })
        }
        public typealias AsyncIterator = HKStatisticsCollectionQueryDescriptor.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKStatisticsCollectionQueryDescriptor.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKStatisticsCollectionQueryDescriptor.Results
}

// ---------------------------------------------------------------- HKStatisticsQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKStatisticsQueryDescriptor {
    public var predicate: HKSamplePredicate<HKQuantitySample>
    public var options: HKStatisticsOptions
    public init(predicate: HKSamplePredicate<HKQuantitySample>, options: HKStatisticsOptions) {
        self.predicate = predicate
        self.options = options
    }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKStatisticsQueryDescriptor: HKAsyncQuery {
    /// nil quando não há amostras (HKError.errorNoData, código 11), como na Apple
    public func result(for healthStore: HKHealthStore) async throws -> HKStatistics? {
        let p = predicate, o = options
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<HKStatistics?, any Error>) in
            let qy = HKStatisticsQuery(quantityType: p.sampleType as! HKQuantityType, quantitySamplePredicate: p.nsPredicate,
                                       options: o) { _, s, error in
                if let s = s { k.resume(returning: s); return }
                if let e = error, _hkString(e.domain) == _hkErrorDomain, e.code == 11 { k.resume(returning: nil); return }
                k.resume(throwing: _hkThrowing(error))
            }
            healthStore.execute(qy)
        }
    }
    public typealias Output = HKStatistics?
}

// ---------------------------------------------------------------- HKUserAnnotatedMedicationQueryDescriptor

@available(iOS 26.0, watchOS 26.0, macCatalyst 26.0, macOS 26.0, visionOS 26.0, *)
public struct HKUserAnnotatedMedicationQueryDescriptor {
    public var predicate: NSPredicate?
    public var limit: Int?
    public init(predicate: NSPredicate? = nil, limit: Int? = nil) {
        self.predicate = predicate
        self.limit = limit
    }
}

@available(iOS 26.0, watchOS 26.0, macCatalyst 26.0, macOS 26.0, visionOS 26.0, *)
extension HKUserAnnotatedMedicationQueryDescriptor: HKAsyncQuery {
    /// o HKUserAnnotatedMedicationQuery entrega um medicamento por chamada, até done
    public func result(for healthStore: HKHealthStore) async throws -> [HKUserAnnotatedMedication] {
        let p = predicate, lim = max(0, limit ?? _hkNoLimit)
        let ch = _HKChannel<HKUserAnnotatedMedication>()
        let qy = HKUserAnnotatedMedicationQuery(predicate: p, limit: lim) { _, m, done, error in
            if let error = error { ch.finish(error); return }
            if let m = m { ch.send(m) }
            if done { ch.finish(nil) }
        }
        healthStore.execute(qy)
        var r: [HKUserAnnotatedMedication] = []
        while let batch = try await ch.receiveBatch() { r.append(contentsOf: batch) }
        return r
    }
    public typealias Output = [HKUserAnnotatedMedication]
}

// ---------------------------------------------------------------- HKVerifiableClinicalRecordQueryDescriptor

@available(iOS 15.4, macCatalyst 15.4, macOS 13.0, *)
@available(watchOS, unavailable)
public struct HKVerifiableClinicalRecordQueryDescriptor {
    public var recordTypes: [HKVerifiableClinicalRecordCredentialType]
    public var sourceTypes: [HKVerifiableClinicalRecordSourceType]
    public var predicate: NSPredicate?
    public init(recordTypes: [HKVerifiableClinicalRecordCredentialType], sourceTypes: [HKVerifiableClinicalRecordSourceType],
                predicate: NSPredicate? = nil) {
        self.recordTypes = recordTypes
        self.sourceTypes = sourceTypes
        self.predicate = predicate
    }
}

@available(iOS 15.4, macCatalyst 15.4, macOS 13.0, *)
@available(watchOS, unavailable)
extension HKVerifiableClinicalRecordQueryDescriptor: HKAsyncQuery {
    public func result(for healthStore: HKHealthStore) async throws -> [HKVerifiableClinicalRecord] {
        let rt = _hkNSArray(recordTypes.map { $0.rawValue })
        let st = _hkNSArray(sourceTypes.map { $0.rawValue })
        let p = predicate
        return try await withCheckedThrowingContinuation { (k: CheckedContinuation<[HKVerifiableClinicalRecord], any Error>) in
            let qy = HKVerifiableClinicalRecordQuery(recordTypes: rt, sourceTypes: st, predicate: p) { _, list, error in
                if let list = list { k.resume(returning: _hkArray(list)) } else { k.resume(throwing: _hkThrowing(error)) }
            }
            healthStore.execute(qy)
        }
    }
    public typealias Output = [HKVerifiableClinicalRecord]
}

// ---------------------------------------------------------------- HKWorkoutEffortRelationshipQueryDescriptor

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, *)
public struct HKWorkoutEffortRelationshipQueryDescriptor {
    public var predicate: NSPredicate?
    public var anchor: HKQueryAnchor?
    public var option: HKWorkoutEffortRelationshipQueryOptions

    public struct Result {
        public let relationships: [HKWorkoutEffortRelationship]
        public let newAnchor: HKQueryAnchor
        internal init(relationships: [HKWorkoutEffortRelationship], newAnchor: HKQueryAnchor) {
            self.relationships = relationships
            self.newAnchor = newAnchor
        }
    }

    public init(predicate: NSPredicate?, anchor: HKQueryAnchor?, option: HKWorkoutEffortRelationshipQueryOptions) {
        self.predicate = predicate
        self.anchor = anchor
        self.option = option
    }

    internal func _query(_ deliver: @escaping (Result?, NSError?) -> Void) -> HKWorkoutEffortRelationshipQuery {
        HKWorkoutEffortRelationshipQuery(predicate: predicate, anchor: anchor, options: option) { _, list, anchor, error in
            if let anchor = anchor, error == nil {
                deliver(Result(relationships: _hkArray(list), newAnchor: anchor), nil)
            } else {
                deliver(nil, error)
            }
        }
    }
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, *)
extension HKWorkoutEffortRelationshipQueryDescriptor: HKAsyncQuery {
    public func result(for healthStore: HKHealthStore) async throws -> HKWorkoutEffortRelationshipQueryDescriptor.Result {
        try await withCheckedThrowingContinuation { (k: CheckedContinuation<Result, any Error>) in
            let qy = _query { r, error in
                if let r = r { k.resume(returning: r) } else { k.resume(throwing: _hkThrowing(error)) }
            }
            healthStore.execute(qy)
        }
    }
    public typealias Output = HKWorkoutEffortRelationshipQueryDescriptor.Result
}

@available(iOS 18.0, watchOS 11.0, macCatalyst 18.0, macOS 15.0, *)
extension HKWorkoutEffortRelationshipQueryDescriptor: HKAsyncSequenceQuery {
    public struct Results: AsyncSequence {
        public typealias Element = HKWorkoutEffortRelationshipQueryDescriptor.Result
        internal let store: HKHealthStore
        internal let descriptor: HKWorkoutEffortRelationshipQueryDescriptor

        public struct Iterator: AsyncIteratorProtocol {
            internal let session: _HKQuerySession<HKWorkoutEffortRelationshipQueryDescriptor.Result>
            public mutating func next() async throws -> HKWorkoutEffortRelationshipQueryDescriptor.Results.Element? {
                session.startIfNeeded()
                return try await session.channel.receive()
            }
            public typealias Element = HKWorkoutEffortRelationshipQueryDescriptor.Results.Element
        }
        public func makeAsyncIterator() -> HKWorkoutEffortRelationshipQueryDescriptor.Results.Iterator {
            let d = descriptor
            return Iterator(session: _HKQuerySession(store: store) { ch in
                // a consulta ObjC não tem updateHandler: um resultado e o fim
                d._query { r, error in
                    if let r = r { ch.send(r); ch.finish(nil) } else { ch.finish(_hkThrowing(error)) }
                }
            })
        }
        public typealias AsyncIterator = HKWorkoutEffortRelationshipQueryDescriptor.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKWorkoutEffortRelationshipQueryDescriptor.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKWorkoutEffortRelationshipQueryDescriptor.Results
}

// ---------------------------------------------------------------- HKWorkoutRouteQueryDescriptor

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
public struct HKWorkoutRouteQueryDescriptor {
    public var workoutRoute: HKWorkoutRoute
    public init(_ workoutRoute: HKWorkoutRoute) { self.workoutRoute = workoutRoute }
}

@available(iOS 15.4, watchOS 8.5, macCatalyst 15.4, macOS 13.0, *)
extension HKWorkoutRouteQueryDescriptor: HKAsyncSequenceQuery {
    public struct Results: AsyncSequence {
        public typealias Element = CLLocation
        internal let store: HKHealthStore
        internal let descriptor: HKWorkoutRouteQueryDescriptor

        public struct Iterator: AsyncIteratorProtocol {
            @usableFromInline internal var locationIterator: Array<CLLocation>.Iterator?
            internal let session: _HKQuerySession<[CLLocation]>

            internal init(session: _HKQuerySession<[CLLocation]>) {
                self.session = session
                self.locationIterator = nil
            }
            /// o próximo lote de posições do HKWorkoutRouteQuery; nil no fim da rota
            @usableFromInline internal mutating func nextLocationIterator() async throws -> Array<CLLocation>.Iterator? {
                session.startIfNeeded()
                while let batch = try await session.channel.receive() {
                    if !batch.isEmpty { return batch.makeIterator() }
                }
                return nil
            }
            @inlinable public mutating func next() async throws -> HKWorkoutRouteQueryDescriptor.Results.Element? {
                guard let next = locationIterator?.next() else {
                    locationIterator = try await nextLocationIterator()
                    return locationIterator?.next()
                }
                return next
            }
            public typealias Element = HKWorkoutRouteQueryDescriptor.Results.Element
        }
        public func makeAsyncIterator() -> HKWorkoutRouteQueryDescriptor.Results.Iterator {
            let route = descriptor.workoutRoute
            return Iterator(session: _HKQuerySession(store: store) { ch in
                HKWorkoutRouteQuery(route: route) { _, locs, done, error in
                    if let error = error { ch.finish(error); return }
                    if let locs = locs { ch.send(_hkArray(locs, as: CLLocation.self)) }
                    if done { ch.finish(nil) }
                }
            })
        }
        public typealias AsyncIterator = HKWorkoutRouteQueryDescriptor.Results.Iterator
    }
    public func results(for healthStore: HKHealthStore) -> HKWorkoutRouteQueryDescriptor.Results {
        Results(store: healthStore, descriptor: self)
    }
    public typealias Sequence = HKWorkoutRouteQueryDescriptor.Results
}

// ---------------------------------------------------------------- HKElectrocardiogramQuery.Result

@available(iOS 14.0, watchOS 7.0, macCatalyst 14.0, macOS 13.0, *)
extension HKElectrocardiogramQuery {
    public enum Result {
        case measurement(HKElectrocardiogram.VoltageMeasurement)
        case error(any Error)
        case done
    }
    public convenience init(_ ecg: HKElectrocardiogram, dataHandler: @escaping (HKElectrocardiogramQuery, HKElectrocardiogramQuery.Result) -> Void) {
        self.init(electrocardiogram: ecg) { q, m, done, error in
            if let error = error { dataHandler(q, .error(error)); return }
            if let m = m { dataHandler(q, .measurement(m)) }
            if done { dataHandler(q, .done) }
        }
    }
}
