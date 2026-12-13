// mOS — mais API do overlay Dispatch do SDK (assinaturas da interface pública; implementação do mOS sobre o
// libdispatch em C do libSystem): DispatchWallTime menos intervalo, as fontes de dados do usuário (add/or/replace),
// os handlers com DispatchWorkItem, os nomes antigos de agendamento do timer, os eventos de pressão de memória de
// limite do processo e asyncAndWait.

@_silgen_name("dispatch_source_merge_data")
internal func _mos_source_merge_data(_ s: DispatchSource, _ value: UInt)

public func - (time: DispatchWallTime, seconds: Double) -> DispatchWallTime { return time + (-seconds) }

public func - (time: DispatchWallTime, interval: DispatchTimeInterval) -> DispatchWallTime {
    return time + (-Double(interval._nanoseconds) / 1_000_000_000)
}

extension DispatchSource {
    public static func makeUserDataAddSource(queue: DispatchQueue? = nil) -> DispatchSourceUserDataAdd {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_data_add"), 0, 0, queue),
                DispatchSourceUserDataAdd.self)
    }
    public static func makeUserDataOrSource(queue: DispatchQueue? = nil) -> DispatchSourceUserDataOr {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_data_or"), 0, 0, queue),
                DispatchSourceUserDataOr.self)
    }
    public static func makeUserDataReplaceSource(queue: DispatchQueue? = nil) -> DispatchSourceUserDataReplace {
        _mos_as(_mos_source_create(_mos_source_type("_dispatch_source_type_data_replace"), 0, 0, queue),
                DispatchSourceUserDataReplace.self)
    }
}

extension DispatchSourceUserDataAdd {
    /// Soma `data` ao valor pendente e dispara o handler de eventos.
    public func add(data: UInt) { _mos_source_merge_data(_mos_src(self), data) }
}

extension DispatchSourceUserDataOr {
    /// Faz OU de `data` com o valor pendente e dispara o handler de eventos.
    public func or(data: UInt) { _mos_source_merge_data(_mos_src(self), data) }
}

extension DispatchSourceUserDataReplace {
    /// Troca o valor pendente por `data` e dispara o handler de eventos.
    public func replace(data: UInt) { _mos_source_merge_data(_mos_src(self), data) }
}

extension DispatchSourceProtocol {
    public func setCancelHandler(handler: DispatchWorkItem) {
        setCancelHandler(qos: .unspecified, flags: [], handler: { handler.perform() })
    }
    public func setRegistrationHandler(handler: DispatchWorkItem) {
        setRegistrationHandler(qos: .unspecified, flags: [], handler: { handler.perform() })
    }
}

extension DispatchSourceTimer {
    @available(swift, deprecated: 4, renamed: "schedule(deadline:repeating:leeway:)")
    public func scheduleOneshot(deadline: DispatchTime, leeway: DispatchTimeInterval = .nanoseconds(0)) {
        schedule(deadline: deadline, leeway: leeway)
    }
    @available(swift, deprecated: 4, renamed: "schedule(wallDeadline:repeating:leeway:)")
    public func scheduleOneshot(wallDeadline: DispatchWallTime, leeway: DispatchTimeInterval = .nanoseconds(0)) {
        schedule(wallDeadline: wallDeadline, leeway: leeway)
    }
    @available(swift, deprecated: 4, renamed: "schedule(deadline:repeating:leeway:)")
    public func scheduleRepeating(deadline: DispatchTime, interval: DispatchTimeInterval,
                                  leeway: DispatchTimeInterval = .nanoseconds(0)) {
        schedule(deadline: deadline, repeating: interval, leeway: leeway)
    }
    @available(swift, deprecated: 4, renamed: "schedule(deadline:repeating:leeway:)")
    public func scheduleRepeating(deadline: DispatchTime, interval: Double, leeway: DispatchTimeInterval = .nanoseconds(0)) {
        schedule(deadline: deadline, repeating: interval, leeway: leeway)
    }
    @available(swift, deprecated: 4, renamed: "schedule(wallDeadline:repeating:leeway:)")
    public func scheduleRepeating(wallDeadline: DispatchWallTime, interval: DispatchTimeInterval,
                                  leeway: DispatchTimeInterval = .nanoseconds(0)) {
        schedule(wallDeadline: wallDeadline, repeating: interval, leeway: leeway)
    }
    @available(swift, deprecated: 4, renamed: "schedule(wallDeadline:repeating:leeway:)")
    public func scheduleRepeating(wallDeadline: DispatchWallTime, interval: Double,
                                  leeway: DispatchTimeInterval = .nanoseconds(0)) {
        schedule(wallDeadline: wallDeadline, repeating: interval, leeway: leeway)
    }
}

extension DispatchSource.MemoryPressureEvent: CustomStringConvertible {
    /// Os bits de limite de memória do processo e do status do MSL (os valores do libdispatch do macOS).
    public static var procLimitWarn: DispatchSource.MemoryPressureEvent { .init(rawValue: 0x10) }
    public static var procLimitCritical: DispatchSource.MemoryPressureEvent { .init(rawValue: 0x20) }
    public static var mslStatus: DispatchSource.MemoryPressureEvent { .init(rawValue: 0xf000_0000) }

    public var description: String {
        var partes: [String] = []
        if contains(.normal) { partes.append("normal") }
        if contains(.warning) { partes.append("warning") }
        if contains(.critical) { partes.append("critical") }
        if contains(.procLimitWarn) { partes.append("procLimitWarn") }
        if contains(.procLimitCritical) { partes.append("procLimitCritical") }
        if contains(.mslStatus) { partes.append("mslStatus") }
        return "[" + partes.joined(separator: ", ") + "]"
    }
}

extension DispatchQueue {
    /// Põe o trabalho na fila e espera ele terminar. O libdispatch do mOS executa como o sync: o efeito para quem
    /// chama é o mesmo (o bloco roda na fila, em ordem com o que já estava nela).
    public func asyncAndWait(execute workItem: DispatchWorkItem) { sync(execute: workItem) }
    public func asyncAndWait<T>(execute work: () throws -> T) rethrows -> T { try sync(execute: work) }
    public func asyncAndWait<T>(flags: DispatchWorkItemFlags, execute work: () throws -> T) rethrows -> T {
        try sync(flags: flags, execute: work)
    }
}
