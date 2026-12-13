// mOS — System.SensitiveRawBuffer (System do macOS 27, sem equivalente no swift-system 1.9.0). Implementação própria
// pela interface pública do SDK (libswiftSystem.tbd): um buffer de bytes não copiável para segredos. A memória é
// zerada antes de ser devolvida (deinit) e as leituras só saem pelos métodos "insecure", como na API da Apple.
// O macOS ainda tira essas páginas do core dump e do swap; o mOS não tem core dump nem swap, então não há o que marcar.

import Darwin

@frozen
public struct SensitiveRawBuffer: ~Copyable {
    @usableFromInline
    internal let _ptr: UnsafeMutableRawBufferPointer

    /// buffer de `byteCount` bytes, todos zero
    public init(byteCount: Int) {
        precondition(byteCount >= 0, "SensitiveRawBuffer: byteCount negativo")
        let p = UnsafeMutableRawBufferPointer.allocate(byteCount: Swift.max(byteCount, 1), alignment: 16)
        _ptr = UnsafeMutableRawBufferPointer(rebasing: p[0..<byteCount])
        if byteCount > 0 { memset(_ptr.baseAddress!, 0, byteCount) }
    }

    public init<C: Collection>(copyFrom bytes: C) where C.Element == UInt8 {
        self.init(byteCount: bytes.count)
        var i = 0
        for b in bytes { _ptr[i] = b; i += 1 }
    }

    public var byteCount: Int { _ptr.count }

    public func writeByte(_ index: Int, value: UInt8) {
        precondition(index >= 0 && index < _ptr.count, "SensitiveRawBuffer: índice fora do buffer")
        _ptr[index] = value
    }

    public func insecureReadByte(_ index: Int) -> UInt8 {
        precondition(index >= 0 && index < _ptr.count, "SensitiveRawBuffer: índice fora do buffer")
        return _ptr[index]
    }

    public func withInsecureBytes<R: ~Copyable, E: Error>(_ body: (RawSpan) throws(E) -> R) throws(E) -> R {
        let span = RawSpan(_unsafeBytes: UnsafeRawBufferPointer(_ptr))
        return try body(span)
    }

    public func withInsecureMutableBytes<R: ~Copyable, E: Error>(
        _ body: (inout MutableRawSpan) throws(E) -> R
    ) throws(E) -> R {
        var span = MutableRawSpan(_unsafeBytes: _ptr)
        return try body(&span)
    }

    public func clone() -> SensitiveRawBuffer {
        let c = SensitiveRawBuffer(byteCount: _ptr.count)
        if _ptr.count > 0 { memcpy(c._ptr.baseAddress!, _ptr.baseAddress!, _ptr.count) }
        return c
    }

    deinit {
        // zera por um ponteiro volátil para o otimizador não tirar a escrita (memset_s faz o mesmo no macOS)
        if let b = _ptr.baseAddress, _ptr.count > 0 { _ = memset_s(b, _ptr.count, 0, _ptr.count) }
        _ptr.deallocate()
    }
}
