// mOS — o resto da API de filas do overlay Dispatch do SDK (assinaturas da interface pública; implementação do mOS):
// DispatchConcurrentQueue e DispatchWorkloop com Attributes, asyncUnsafe/asyncAfterUnsafe (macOS 14), DispatchQueue
// como TaskExecutor (macOS 15.4) e o isIsolatingCurrentContext dos executores seriais (macOS 26).

import _Concurrency

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension DispatchConcurrentQueue {
    public struct Attributes: OptionSet, Sendable {
        public let rawValue: UInt64
        public init(rawValue: UInt64) { self.rawValue = rawValue }
        public static let initiallyInactive = Attributes(rawValue: 1 << 2)
    }

    public convenience init(label: String, qos: DispatchQoS = .unspecified, attributes: Attributes = [],
                            autoreleaseFrequency: DispatchQueue.AutoreleaseFrequency = .workItem,
                            target: DispatchQueue? = nil) {
        self.init(__label: label, attr: _mos_queue_attr(concurrent: true, inactive: attributes.contains(.initiallyInactive),
                                                        autorelease: autoreleaseFrequency, qos: qos), queue: target)
    }
}

@available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
extension DispatchWorkloop {
    /// Sem opções públicas no SDK (o conjunto é vazio); fica para o OptionSet.
    public struct Attributes: OptionSet, Sendable {
        public let rawValue: UInt64
        public init(rawValue: UInt64) { self.rawValue = rawValue }
    }

    /// Como no overlay da Apple: cria inativo, aplica a frequência de autorelease e o workgroup, depois ativa
    /// (ativar é o que tira o workloop do estado configurável).
    public convenience init(label: String, attributes: Attributes = [],
                            autoreleaseFrequency: DispatchQueue.AutoreleaseFrequency = .inherit,
                            osWorkgroup: WorkGroup? = nil) {
        self.init(__label: label)
        switch autoreleaseFrequency {
        case .inherit: break
        case .workItem: _mos_workloop_autorelease(self, 1)
        case .never: _mos_workloop_autorelease(self, 2)
        }
        if let osWorkgroup { _mos_workloop_workgroup(self, osWorkgroup) }
        _mos_activate(self)
    }
}

@_silgen_name("dispatch_workloop_set_autorelease_frequency")
internal func _mos_workloop_autorelease(_ w: DispatchWorkloop, _ frequency: UInt)
@_silgen_name("dispatch_workloop_set_os_workgroup")
internal func _mos_workloop_workgroup(_ w: DispatchWorkloop, _ wg: WorkGroup)

extension DispatchQueue {
    /// Como async, sem exigir @Sendable do bloco (macOS 14).
    @available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
    public func asyncUnsafe(group: DispatchGroup? = nil, qos: DispatchQoS = .unspecified,
                            flags: DispatchWorkItemFlags = [], execute work: @escaping @convention(block) () -> Void) {
        if let group = group {
            group.enter()
            _mos_async(self) { work(); group.leave() }
        } else {
            _mos_async(self, work)
        }
    }

    @available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
    public func asyncAfterUnsafe(deadline: DispatchTime, qos: DispatchQoS = .unspecified,
                                 flags: DispatchWorkItemFlags = [], execute work: @escaping @convention(block) () -> Void) {
        _mos_after(deadline.rawValue, self, work)
    }

    @available(macOS 14.0, iOS 17.0, tvOS 17.0, watchOS 10.0, *)
    public func asyncAfterUnsafe(wallDeadline: DispatchWallTime, qos: DispatchQoS = .unspecified,
                                 flags: DispatchWorkItemFlags = [], execute work: @escaping @convention(block) () -> Void) {
        _mos_after(wallDeadline.rawValue, self, work)
    }
}

/// Executor de tarefa: um job posto aqui roda com dispatch_async_f na fila, sem executor serial atual.
@available(macOS 15.4, iOS 18.4, tvOS 18.4, watchOS 11.4, *)
extension DispatchQueue: TaskExecutor {
    public func enqueue(_ job: UnownedJob) {
        let ctx = UnsafeMutableRawPointer.allocate(byteCount: MemoryLayout<(UnownedJob, UnownedTaskExecutor)>.stride,
                                                   alignment: MemoryLayout<(UnownedJob, UnownedTaskExecutor)>.alignment)
        ctx.initializeMemory(as: (UnownedJob, UnownedTaskExecutor).self, repeating: (job, asUnownedTaskExecutor()),
                             count: 1)
        _mos_async_f(self, ctx, _mos_run_task_job)
    }

    public func asUnownedTaskExecutor() -> UnownedTaskExecutor { UnownedTaskExecutor(ordinary: self) }
}

internal let _mos_run_task_job: @convention(c) (UnsafeMutableRawPointer?) -> Void = { ctx in
    let p = ctx!.assumingMemoryBound(to: (UnownedJob, UnownedTaskExecutor).self)
    let (job, ex) = p.move()
    ctx!.deallocate()
    job.runSynchronously(on: ex)
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, watchOS 26.0, visionOS 26.0, *)
extension _DispatchSerialExecutorQueue {
    /// Se o contexto atual está isolado por esta fila. O libdispatch do mOS não guarda a pilha de filas em execução
    /// de um jeito que se consulte daqui: devolve nil ("não sei"), e o runtime cai no checkIsolated.
    public func isIsolatingCurrentContext() -> Bool? { return nil }
}
