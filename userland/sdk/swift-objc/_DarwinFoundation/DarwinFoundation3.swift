// mOS — _DarwinFoundation3 (abi Darwin): sinais e processos do overlay Darwin, como o SDK do macOS 15+ separa.
// Assinaturas da interface pública do SDK; implementação do mOS.

import Darwin

public var SIG_DFL: sig_t? { return nil }
public var SIG_IGN: sig_t { return unsafeBitCast(1, to: sig_t.self) }
public var SIG_ERR: sig_t { return unsafeBitCast(-1, to: sig_t.self) }
public var SIG_HOLD: sig_t { return unsafeBitCast(5, to: sig_t.self) }

@_silgen_name("fork") internal func _mos_c_fork() -> Int32
@_silgen_name("vfork") internal func _mos_c_vfork() -> Int32

// Indisponíveis em Swift (o SDK manda usar threads ou posix_spawn), mas exportadas: binários antigos ligam nelas.
@available(*, unavailable, message: "Please use threads or posix_spawn*()")
public func fork() -> Int32 { return _mos_c_fork() }
@available(*, unavailable, message: "Please use threads or posix_spawn*()")
public func vfork() -> Int32 { return _mos_c_vfork() }
