// mOS — o resto da API de DispatchData do overlay Dispatch do SDK (assinaturas da interface pública; implementação
// do mOS): Deallocator e init(bytesNoCopy:deallocator:), enumerateBytes, append(_:count:) e append<T>,
// copyBytes(to:from:), subscript(bounds:) e region(location:).
// O dispatch_data_t do mOS tem uma região contígua só: enumerateBytes chama o bloco uma vez, e region(location:)
// devolve os dados inteiros com o deslocamento pedido.

import Darwin

extension DispatchData {
  /// Quem libera o buffer passado a init(bytesNoCopy:deallocator:).
  public enum Deallocator: Sendable {
    /// free() (o buffer veio do malloc)
    case free
    /// munmap() (o buffer veio do mmap)
    case unmap
    /// o bloco, na fila dada (ou em qualquer uma, se nil)
    @preconcurrency case custom(DispatchQueue?, @Sendable @convention(block) () -> Void)
  }

  /// Copia os bytes e já devolve o buffer a quem o alocou: o efeito para quem chama é o mesmo do sem cópia (o buffer
  /// não pode ser mexido depois da chamada), e os dados do mOS ficam donos de uma região só.
  internal static func _mos_devolve(_ p: UnsafeRawPointer?, _ n: Int, _ d: Deallocator) {
    switch d {
    case .free:
      Darwin.free(UnsafeMutableRawPointer(mutating: p))
    case .unmap:
      if let p = p { _ = munmap(UnsafeMutableRawPointer(mutating: p), n) }
    case .custom(let q, let bloco):
      if let q = q { q.async(execute: bloco) } else { bloco() }
    }
  }

  @available(swift, deprecated: 4, message: "Use init(bytesNoCopy: UnsafeRawBufferPointer, deallocater: Deallocator) instead")
  public init(bytesNoCopy bytes: UnsafeBufferPointer<UInt8>, deallocator: Deallocator = .free) {
    self.init(bytes: UnsafeRawBufferPointer(bytes))
    DispatchData._mos_devolve(UnsafeRawPointer(bytes.baseAddress), bytes.count, deallocator)
  }

  public init(bytesNoCopy bytes: UnsafeRawBufferPointer, deallocator: Deallocator = .free) {
    self.init(bytes: bytes)
    DispatchData._mos_devolve(bytes.baseAddress, bytes.count, deallocator)
  }

  public func enumerateBytes(
    _ block: (_ buffer: UnsafeBufferPointer<UInt8>, _ byteIndex: Int, _ stop: inout Bool) -> Void
  ) {
    var parar = false
    let n = count
    guard n > 0 else { return }
    withUnsafeBytes { (p: UnsafePointer<UInt8>) in
      block(UnsafeBufferPointer(start: p, count: n), 0, &parar)
    }
  }

  @available(swift, obsoleted: 4.2, renamed: "enumerateBytes(_:)")
  public func enumerateBytes(
    block: (_ buffer: UnsafeBufferPointer<UInt8>, _ byteIndex: Int, _ stop: inout Bool) -> Void
  ) {
    enumerateBytes(block)
  }

  public mutating func append(_ bytes: UnsafePointer<UInt8>, count: Int) {
    append(UnsafeRawBufferPointer(start: bytes, count: count))
  }

  public mutating func append<SourceType>(_ buffer: UnsafeBufferPointer<SourceType>) {
    append(UnsafeRawBufferPointer(buffer))
  }

  public func copyBytes(to pointer: UnsafeMutablePointer<UInt8>, from range: Range<Int>) {
    precondition(range.lowerBound >= 0 && range.upperBound <= count, "DispatchData.copyBytes: intervalo fora dos dados")
    guard !range.isEmpty else { return }
    withUnsafeBytes { (p: UnsafePointer<UInt8>) in
      pointer.update(from: p + range.lowerBound, count: range.count)
    }
  }

  public func copyBytes(to pointer: UnsafeMutableRawBufferPointer, from range: Range<Int>) {
    precondition(range.count <= pointer.count, "DispatchData.copyBytes: o destino é menor que o intervalo")
    guard let dst = pointer.baseAddress else { return }
    copyBytes(to: dst.assumingMemoryBound(to: UInt8.self), from: range)
  }

  public subscript(bounds: Range<Int>) -> Slice<DispatchData> {
    return Slice(base: self, bounds: bounds)
  }

  public func region(location: Int) -> (data: DispatchData, offset: Int) {
    precondition(location >= 0 && location < count, "DispatchData.region: posição fora dos dados")
    return (self, 0)
  }
}
