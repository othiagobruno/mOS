// mOS — o resto do overlay Darwin do SDK que o MOSDarwin.swift não cobre: noErr, os audit tokens com Hashable e
// Codable, e o p_starttime do extern_proc. Assinaturas da interface pública do SDK; implementação do mOS.

public var noErr: Int32 { return 0 }

/// O audit token do kernel (todos os campos 0) e o inválido (todos 0xFFFFFFFF).
public let KERNEL_AUDIT_TOKEN_VALUE: (UInt32, UInt32, UInt32, UInt32, UInt32, UInt32, UInt32, UInt32) =
  (0, 0, 0, 0, 0, 0, 0, 0)
public let INVALID_AUDIT_TOKEN_VALUE: (UInt32, UInt32, UInt32, UInt32, UInt32, UInt32, UInt32, UInt32) =
  (.max, .max, .max, .max, .max, .max, .max, .max)

extension audit_token_t {
  @usableFromInline internal var _mos_campos: [UInt32] {
    let v = val
    return [v.0, v.1, v.2, v.3, v.4, v.5, v.6, v.7]
  }
}

extension audit_token_t: Equatable {
  public static func == (a: audit_token_t, b: audit_token_t) -> Bool { return a._mos_campos == b._mos_campos }
}

extension audit_token_t: Hashable {
  public func hash(into hasher: inout Hasher) {
    for c in _mos_campos { hasher.combine(c) }
  }
}

extension audit_token_t: Codable {
  public init(from decoder: Decoder) throws {
    var c = try decoder.unkeyedContainer()
    var v = [UInt32]()
    for _ in 0..<8 { v.append(try c.decode(UInt32.self)) }
    self.init(val: (v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]))
  }
  public func encode(to encoder: Encoder) throws {
    var c = encoder.unkeyedContainer()
    for x in _mos_campos { try c.encode(x) }
  }
}

extension extern_proc {
  // #define p_starttime p_un.__p_starttime (sys/proc.h)
  public var p_starttime: timeval {
    get { return p_un.__p_starttime }
    set { p_un.__p_starttime = newValue }
  }
}
