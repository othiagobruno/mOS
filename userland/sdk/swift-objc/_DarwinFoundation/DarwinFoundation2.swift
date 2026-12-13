// mOS — _DarwinFoundation2 (abi Darwin): stdio e tempo do overlay Darwin, como o SDK do macOS 15+ separa.
// Assinaturas da interface pública do SDK; implementação do mOS.

import Darwin

public var stdin: UnsafeMutablePointer<FILE> {
  get { return __stdinp }
  set { __stdinp = newValue }
}
public var stdout: UnsafeMutablePointer<FILE> {
  get { return __stdoutp }
  set { __stdoutp = newValue }
}
public var stderr: UnsafeMutablePointer<FILE> {
  get { return __stderrp }
  set { __stderrp = newValue }
}

public func dprintf(_ fd: Int, _ format: UnsafePointer<Int8>, _ args: CVarArg...) -> Int32 {
  return withVaList(args) { va in vdprintf(Int32(fd), format, va) }
}

public func snprintf(ptr: UnsafeMutablePointer<Int8>, _ len: Int, _ format: UnsafePointer<Int8>, _ args: CVarArg...) -> Int32 {
  return withVaList(args) { va in vsnprintf(ptr, len, format, va) }
}

// Duration <-> timeval / timespec. Duration guarda (segundos, attossegundos); 1 µs = 10¹² as, 1 ns = 10⁹ as.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, visionOS 1.0, *)
extension timeval {
  public init(_ duration: Duration) {
    let (s, a) = duration.components
    self.init(tv_sec: Int(s), tv_usec: Int32(a / 1_000_000_000_000))
  }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, visionOS 1.0, *)
extension Duration {
  public init(_ tv: timeval) {
    self = .seconds(tv.tv_sec) + .microseconds(tv.tv_usec)
  }
  public init(_ ts: timespec) {
    self = .seconds(ts.tv_sec) + .nanoseconds(ts.tv_nsec)
  }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, visionOS 1.0, *)
extension timespec {
  public init(_ duration: Duration) {
    let (s, a) = duration.components
    self.init(tv_sec: Int(s), tv_nsec: Int(a / 1_000_000_000))
  }
}
