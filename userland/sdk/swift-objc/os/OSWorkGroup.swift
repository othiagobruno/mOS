// mOS — a extensão Swift do os_workgroup_t (WorkGroup) que o overlay os do SDK tem: porta mach, join/leave com
// JoinToken, cancelamento, arena de trabalho, o intervalo (start/updateDeadline/finish) e o init do
// WorkGroupParallel. Tudo vai às funções os_workgroup_* do libSystem (userland/libsystem/dispatch_workgroup.c).
//
// As funções C vêm por @_silgen_name: os argumentos são ponteiros e inteiros, em que a convenção Swift e a do C
// coincidem (como o _mos_unfair_lock do os.swift). Os inits de conveniência são funções estáticas com o nome da
// entrada "alocadora" (fC) do SDK, porque a classe só existe para o runtime; a entrada fc está em mos_os_compat.c.

import Dispatch

@_silgen_name("os_workgroup_copy_port")
internal func _mos_wg_copy_port(_ wg: WorkGroup, _ out: UnsafeMutablePointer<UInt32>) -> Int32
@_silgen_name("os_workgroup_create_with_port")
internal func _mos_wg_create_with_port(_ name: UnsafePointer<CChar>?, _ port: UInt32) -> WorkGroup?
@_silgen_name("os_workgroup_create_with_workgroup")
internal func _mos_wg_create_with_workgroup(_ name: UnsafePointer<CChar>?, _ wg: WorkGroup) -> WorkGroup?
@_silgen_name("os_workgroup_join")
internal func _mos_wg_join(_ wg: WorkGroup, _ token: UnsafeMutableRawPointer) -> Int32
@_silgen_name("os_workgroup_leave")
internal func _mos_wg_leave(_ wg: WorkGroup, _ token: UnsafeMutableRawPointer)
@_silgen_name("os_workgroup_cancel")
internal func _mos_wg_cancel(_ wg: WorkGroup)
@_silgen_name("os_workgroup_testcancel")
internal func _mos_wg_testcancel(_ wg: WorkGroup) -> Bool
@_silgen_name("os_workgroup_max_parallel_threads")
internal func _mos_wg_max_parallel_threads(_ wg: WorkGroup, _ attr: UnsafeMutableRawPointer?) -> Int32
@_silgen_name("os_workgroup_set_working_arena")
internal func _mos_wg_set_working_arena(_ wg: WorkGroup, _ arena: UnsafeMutableRawPointer?, _ maxWorkers: UInt32,
                                        _ destruct: @convention(c) (UnsafeMutableRawPointer?) -> Void) -> Int32
@_silgen_name("os_workgroup_get_working_arena")
internal func _mos_wg_get_working_arena(_ wg: WorkGroup, _ indexOut: UnsafeMutablePointer<UInt32>) -> UnsafeMutableRawPointer?
@_silgen_name("os_workgroup_interval_start")
internal func _mos_wg_interval_start(_ wg: WorkGroup, _ start: UInt64, _ deadline: UInt64, _ data: UnsafeMutableRawPointer?) -> Int32
@_silgen_name("os_workgroup_interval_update")
internal func _mos_wg_interval_update(_ wg: WorkGroup, _ deadline: UInt64, _ data: UnsafeMutableRawPointer?) -> Int32
@_silgen_name("os_workgroup_interval_finish")
internal func _mos_wg_interval_finish(_ wg: WorkGroup, _ data: UnsafeMutableRawPointer?) -> Int32
@_silgen_name("os_workgroup_parallel_create")
internal func _mos_wg_parallel_create(_ name: UnsafePointer<CChar>?, _ attr: UnsafeMutableRawPointer?) -> WorkGroupParallel?

extension WorkGroup {
    public func copyPort() -> UInt32 {
        var port: UInt32 = 0
        return _mos_wg_copy_port(self, &port) == 0 ? port : 0
    }

    /// WorkGroup(port:name:): o workgroup de outro processo a partir da porta que o copyPort() dele deu
    @_silgen_name("$sSo15OS_os_workgroupC0B0E4port4nameABSgs6UInt32V_SSSgtcfC")
    public static func _mosMake(port: UInt32, name: String?) -> WorkGroup? {
        guard let name else { return _mos_wg_create_with_port(nil, port) }
        return name.withCString { _mos_wg_create_with_port($0, port) }
    }

    public func copy(name: String? = nil) -> WorkGroup? {
        guard let name else { return _mos_wg_create_with_workgroup(nil, self) }
        return name.withCString { _mos_wg_create_with_workgroup($0, self) }
    }

    /// o os_workgroup_join_token_s: 4 + 36 bytes no x86_64, 4 + 28 no arm64; 40 cabem nos dois
    public struct JoinToken {
        internal var storage: (UInt64, UInt64, UInt64, UInt64, UInt64) = (0, 0, 0, 0, 0)
    }

    public func join() -> JoinToken {
        var token = JoinToken()
        _ = withUnsafeMutableBytes(of: &token.storage) { _mos_wg_join(self, $0.baseAddress!) }
        return token
    }

    public func leave(token: JoinToken) {
        var t = token
        withUnsafeMutableBytes(of: &t.storage) { _mos_wg_leave(self, $0.baseAddress!) }
    }

    public func cancel() { _mos_wg_cancel(self) }

    public var isCancelled: Bool { _mos_wg_testcancel(self) }

    public var maxParallelThreads: Int { Int(_mos_wg_max_parallel_threads(self, nil)) }

    public func setWorkingArena(arena: UnsafeMutableRawPointer?, max_workers: UInt32,
                                destruct: @convention(c) (UnsafeMutableRawPointer?) -> Void) {
        _ = _mos_wg_set_working_arena(self, arena, max_workers, destruct)
    }

    public typealias Index = UInt32

    public var workingArena: (UnsafeMutableRawPointer?, Index) {
        var index: UInt32 = 0
        let arena = _mos_wg_get_working_arena(self, &index)
        return (arena, index)
    }

    // o intervalo (no SDK pela conformidade Repeatable); só tem efeito num WorkGroupInterval, como no macOS
    public func start(at timestamp: UInt64, deadline: UInt64) { _ = _mos_wg_interval_start(self, timestamp, deadline, nil) }
    public func updateDeadline(deadline: UInt64) { _ = _mos_wg_interval_update(self, deadline, nil) }
    public func finish() { _ = _mos_wg_interval_finish(self, nil) }
}

extension WorkGroupParallel {
    /// WorkGroupParallel(name:)
    @_silgen_name("$sSo24OS_os_workgroup_parallelC0B0E4nameABSgSSSg_tcfC")
    public static func _mosMake(name: String?) -> WorkGroupParallel? {
        guard let name else { return _mos_wg_parallel_create(nil, nil) }
        return name.withCString { _mos_wg_parallel_create($0, nil) }
    }
}
