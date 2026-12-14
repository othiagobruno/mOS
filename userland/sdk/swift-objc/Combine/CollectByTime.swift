// mOS — Combine.framework: Publishers.CollectByTime e Publishers.TimeGroupingStrategy, com a API e os nomes da Apple
// (Combine.swiftinterface do MacOSX.sdk), que o OpenCombine não tem. Compilado junto do OpenCombine no módulo Combine.
//
// collect(.byTime(agendador, intervalo)) junta os valores de cima e entrega um vetor a cada intervalo, no agendador.
// collect(.byTimeOrCount(agendador, intervalo, n)) entrega também quando o vetor chega a n, sem esperar o intervalo.
// Um intervalo sem valores não entrega nada. No fim de cima, o que sobrou sai num último vetor, e depois vem o fim.
// O publicador de cima recebe demanda ilimitada. Os vetores prontos esperam a demanda de baixo numa fila.

extension Publishers {
    /// Como `collect(_:options:)` agrupa os valores: por tempo, ou por tempo ou contagem, o que vier antes.
    public enum TimeGroupingStrategy<Context: Scheduler> {
        case byTime(Context, Context.SchedulerTimeType.Stride)
        case byTimeOrCount(Context, Context.SchedulerTimeType.Stride, Int)
    }

    /// Publica os valores de cima em vetores, conforme a estratégia de tempo (e de contagem).
    public struct CollectByTime<Upstream: Publisher, Context: Scheduler>: Publisher {
        public typealias Output = [Upstream.Output]
        public typealias Failure = Upstream.Failure

        public let upstream: Upstream
        public let strategy: Publishers.TimeGroupingStrategy<Context>
        public let options: Context.SchedulerOptions?

        public init(upstream: Upstream, strategy: Publishers.TimeGroupingStrategy<Context>, options: Context.SchedulerOptions?) {
            self.upstream = upstream
            self.strategy = strategy
            self.options = options
        }

        public func receive<S: Subscriber>(subscriber: S) where Failure == S.Failure, Output == S.Input {
            let inner = _MOSCollectByTimeInner<Upstream.Output, Context, S>(subscriber, strategy, options)
            upstream.subscribe(inner)
        }
    }
}

extension Publisher {
    /// Junta os valores em vetores por tempo (`.byTime`) ou por tempo ou contagem (`.byTimeOrCount`).
    public func collect<S: Scheduler>(_ strategy: Publishers.TimeGroupingStrategy<S>,
                                      options: S.SchedulerOptions? = nil) -> Publishers.CollectByTime<Self, S> {
        Publishers.CollectByTime(upstream: self, strategy: strategy, options: options)
    }
}

private final class _MOSCollectByTimeInner<Input, Context: Scheduler, Downstream: Subscriber>: Subscriber, Subscription,
    CustomStringConvertible where Downstream.Input == [Input] {
    typealias Failure = Downstream.Failure

    private let lock = UnfairLock.allocate()
    private let context: Context
    private let interval: Context.SchedulerTimeType.Stride
    private let maxCount: Int?
    private let options: Context.SchedulerOptions?
    private var downstream: Downstream?
    private var upstream: Subscription?
    private var timer: Cancellable?
    private var buffer: [Input] = []
    private var ready: [[Input]] = []
    private var demand = Subscribers.Demand.none
    private var finishedWith: Subscribers.Completion<Failure>?
    private var done = false
    private var delivering = false

    init(_ downstream: Downstream, _ strategy: Publishers.TimeGroupingStrategy<Context>, _ options: Context.SchedulerOptions?) {
        self.downstream = downstream
        self.options = options
        switch strategy {
        case let .byTime(c, i): context = c; interval = i; maxCount = nil
        case let .byTimeOrCount(c, i, n): context = c; interval = i; maxCount = max(1, n)
        }
    }
    deinit { lock.deallocate() }

    var description: String { "CollectByTime" }

    // MARK: de cima

    func receive(subscription: Subscription) {
        lock.lock()
        if upstream != nil || done { lock.unlock(); subscription.cancel(); return }
        upstream = subscription
        let ds = downstream
        lock.unlock()
        timer = context.schedule(after: context.now.advanced(by: interval), interval: interval, tolerance: context.minimumTolerance,
                                 options: options) { [weak self] in self?.tick() }
        ds?.receive(subscription: self)
        subscription.request(.unlimited)
    }

    func receive(_ input: Input) -> Subscribers.Demand {
        lock.lock()
        if done || finishedWith != nil { lock.unlock(); return .none }
        buffer.append(input)
        let full = maxCount.map { buffer.count >= $0 } ?? false
        if full { ready.append(buffer); buffer = [] }
        lock.unlock()
        if full { context.schedule(options: options) { [weak self] in self?.deliver() } }
        return .none
    }

    func receive(completion: Subscribers.Completion<Failure>) {
        lock.lock()
        if done || finishedWith != nil { lock.unlock(); return }
        if case .finished = completion, !buffer.isEmpty { ready.append(buffer) }
        buffer = []
        finishedWith = completion
        if case .failure = completion { ready = [] }   // como na Apple: a falha sai na hora, sem o que estava guardado
        let t = timer
        timer = nil
        lock.unlock()
        t?.cancel()
        context.schedule(options: options) { [weak self] in self?.deliver() }
    }

    // MARK: de baixo

    func request(_ d: Subscribers.Demand) {
        lock.lock()
        if done { lock.unlock(); return }
        demand += d
        lock.unlock()
        deliver()
    }

    func cancel() {
        lock.lock()
        if done { lock.unlock(); return }
        done = true
        let up = upstream, t = timer
        upstream = nil; timer = nil; downstream = nil; buffer = []; ready = []
        lock.unlock()
        t?.cancel()
        up?.cancel()
    }

    // MARK: entrega

    private func tick() {
        lock.lock()
        if done || buffer.isEmpty { lock.unlock(); return }
        ready.append(buffer)
        buffer = []
        lock.unlock()
        deliver()
    }

    private func deliver() {
        lock.lock()
        if delivering || done { lock.unlock(); return }
        delivering = true
        while true {
            if !ready.isEmpty, demand > 0, let ds = downstream {
                let batch = ready.removeFirst()
                demand -= 1
                lock.unlock()
                let more = ds.receive(batch)
                lock.lock()
                demand += more
                continue
            }
            if ready.isEmpty, let end = finishedWith, let ds = downstream {
                done = true
                downstream = nil
                upstream = nil
                delivering = false
                lock.unlock()
                ds.receive(completion: end)
                return
            }
            break
        }
        delivering = false
        lock.unlock()
    }
}
