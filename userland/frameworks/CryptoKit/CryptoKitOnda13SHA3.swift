// mOS — CryptoKit: SHA-3 (FIPS 202) com os nomes do CryptoKit da Apple. O Keccak é o do libSystem
// (userland/libsystem/cryptokit_pq_onda13.c); o struct copia o estado ao escrever, como os SHA-2 deste framework.
import Foundation

@_silgen_name("mos_ck_sha3_new") private func ck3_new(_ bits: Int32) -> UnsafeMutableRawPointer?
@_silgen_name("mos_ck_sha3_copy") private func ck3_copy(_ h: UnsafeRawPointer) -> UnsafeMutableRawPointer?
@_silgen_name("mos_ck_sha3_update") private func ck3_update(_ h: UnsafeMutableRawPointer, _ d: UnsafeRawPointer?, _ n: Int)
@_silgen_name("mos_ck_sha3_final") private func ck3_final(_ h: UnsafeRawPointer, _ out: UnsafeMutablePointer<UInt8>)
@_silgen_name("mos_ck_sha3_free") private func ck3_free(_ h: UnsafeMutableRawPointer?)
@_silgen_name("mos_ck_equal") private func ck3_equal(_ a: UnsafeRawPointer?, _ b: UnsafeRawPointer?, _ n: Int) -> Int32

private func hex3(_ b: [UInt8]) -> String {
    let h: [Character] = Array("0123456789abcdef")
    var s = ""
    for x in b { s.append(h[Int(x >> 4)]); s.append(h[Int(x & 15)]) }
    return s
}

/* estado Keccak do libSystem, contado por referência */
final class SHA3State: @unchecked Sendable {
    let ctx: UnsafeMutableRawPointer
    let bits: Int32
    init(bits: Int32) { self.bits = bits; ctx = ck3_new(bits)! }
    init(copying o: SHA3State) { bits = o.bits; ctx = ck3_copy(o.ctx)! }
    deinit { ck3_free(ctx) }
    func update(_ p: UnsafeRawBufferPointer) { if p.count > 0 { ck3_update(ctx, p.baseAddress, p.count) } }
    func final() -> [UInt8] {
        var o = [UInt8](repeating: 0, count: Int(bits) / 8)
        o.withUnsafeMutableBufferPointer { ck3_final(ctx, $0.baseAddress!) }
        return o
    }
}

public struct SHA3_256Digest: Digest {
    let b: [UInt8]
    init(_b: [UInt8]) { b = _b }
    public static var byteCount: Int { 32 }
    public func withUnsafeBytes<R>(_ body: (UnsafeRawBufferPointer) throws -> R) rethrows -> R { try b.withUnsafeBytes(body) }
    public var description: String { "SHA3_256 digest: " + hex3(b) }
    public func hash(into hasher: inout Hasher) { b.withUnsafeBytes { hasher.combine(bytes: $0) } }
}
public struct SHA3_384Digest: Digest {
    let b: [UInt8]
    init(_b: [UInt8]) { b = _b }
    public static var byteCount: Int { 48 }
    public func withUnsafeBytes<R>(_ body: (UnsafeRawBufferPointer) throws -> R) rethrows -> R { try b.withUnsafeBytes(body) }
    public var description: String { "SHA3_384 digest: " + hex3(b) }
    public func hash(into hasher: inout Hasher) { b.withUnsafeBytes { hasher.combine(bytes: $0) } }
}
public struct SHA3_512Digest: Digest {
    let b: [UInt8]
    init(_b: [UInt8]) { b = _b }
    public static var byteCount: Int { 64 }
    public func withUnsafeBytes<R>(_ body: (UnsafeRawBufferPointer) throws -> R) rethrows -> R { try b.withUnsafeBytes(body) }
    public var description: String { "SHA3_512 digest: " + hex3(b) }
    public func hash(into hasher: inout Hasher) { b.withUnsafeBytes { hasher.combine(bytes: $0) } }
}

/* taxa do Keccak (bytes) e tamanho do resumo, como na Apple: 136/32, 104/48, 72/64 */
public struct SHA3_256: Sendable {
    public static let blockByteCount: Int = 136
    public static let byteCount: Int = 32
    public typealias Digest = SHA3_256Digest
    var st: SHA3State
    public init() { st = SHA3State(bits: 256) }
    public mutating func update(bufferPointer: UnsafeRawBufferPointer) {
        if !isKnownUniquelyReferenced(&st) { st = SHA3State(copying: st) }
        st.update(bufferPointer)
    }
    public func finalize() -> SHA3_256.Digest { SHA3_256Digest(_b: st.final()) }
}
public struct SHA3_384: Sendable {
    public static let blockByteCount: Int = 104
    public static let byteCount: Int = 48
    public typealias Digest = SHA3_384Digest
    var st: SHA3State
    public init() { st = SHA3State(bits: 384) }
    public mutating func update(bufferPointer: UnsafeRawBufferPointer) {
        if !isKnownUniquelyReferenced(&st) { st = SHA3State(copying: st) }
        st.update(bufferPointer)
    }
    public func finalize() -> SHA3_384.Digest { SHA3_384Digest(_b: st.final()) }
}
public struct SHA3_512: Sendable {
    public static let blockByteCount: Int = 72
    public static let byteCount: Int = 64
    public typealias Digest = SHA3_512Digest
    var st: SHA3State
    public init() { st = SHA3State(bits: 512) }
    public mutating func update(bufferPointer: UnsafeRawBufferPointer) {
        if !isKnownUniquelyReferenced(&st) { st = SHA3State(copying: st) }
        st.update(bufferPointer)
    }
    public func finalize() -> SHA3_512.Digest { SHA3_512Digest(_b: st.final()) }
}
extension SHA3_256: HashFunction {}
extension SHA3_384: HashFunction {}
extension SHA3_512: HashFunction {}

/* atalhos internos de uma passada, usados pelo ML-KEM/ML-DSA/X-Wing (integrityCheckedRepresentation = semente || SHA3-256(pk)) */
func mosSHA3_256(_ b: [UInt8]) -> [UInt8] {
    var h = SHA3_256()
    b.withUnsafeBytes { h.update(bufferPointer: $0) }
    return h.finalize().b
}
func mosConstantTimeEqual(_ a: [UInt8], _ b: [UInt8]) -> Bool {
    a.count == b.count && a.withUnsafeBytes { pa in b.withUnsafeBytes { pb in ck3_equal(pa.baseAddress, pb.baseAddress, a.count) != 0 } }
}
