// mOS — CryptoKit: ML-DSA-65 e ML-DSA-87 (FIPS 204) com os nomes do CryptoKit da Apple. A chave privada é a semente de
// 32 bytes (xi); a assinatura é a "hedged" da norma (32 bytes aleatórios por assinatura), com o contexto da versão pura.
// O núcleo está no libSystem (userland/libsystem/cryptokit_pq_onda13.c) e foi conferido no host contra o macOS:
// as assinaturas do mOS verificam no CryptoKit da Apple e as da Apple verificam aqui.
// Erros como os medidos no macOS 27: semente ou icr de tamanho errado dão incorrectParameterSize, chave pública que não
// bate com a semente dá unwrapFailure, contexto acima de 255 bytes dá underlyingCoreCryptoError(-7).
import Foundation

@_silgen_name("mos_ck_mldsa_public") private func ckd_public(_ k: Int32, _ seed: UnsafePointer<UInt8>?, _ pk: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_mldsa_sign") private func ckd_sign(_ k: Int32, _ seed: UnsafePointer<UInt8>?, _ m: UnsafePointer<UInt8>?, _ ml: Int, _ c: UnsafePointer<UInt8>?, _ cl: Int, _ rnd: UnsafePointer<UInt8>?, _ sig: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_mldsa_verify") private func ckd_verify(_ k: Int32, _ pk: UnsafePointer<UInt8>?, _ pl: Int, _ m: UnsafePointer<UInt8>?, _ ml: Int, _ c: UnsafePointer<UInt8>?, _ cl: Int, _ sig: UnsafePointer<UInt8>?, _ sl: Int) -> Int32
@_silgen_name("mos_ck_random") private func ckd_random(_ buf: UnsafeMutableRawPointer, _ n: Int)

private func dbytes<D: DataProtocol>(_ d: D) -> [UInt8] { var a = [UInt8](); a.reserveCapacity(d.count); for r in d.regions { r.withUnsafeBytes { a.append(contentsOf: $0) } }; return a }
private func drandom(_ n: Int) -> [UInt8] { var a = [UInt8](repeating: 0, count: n); a.withUnsafeMutableBytes { ckd_random($0.baseAddress!, n) }; return a }

/* k = 6 no ML-DSA-65 (pk 1952, assinatura 3309) e 8 no ML-DSA-87 (pk 2592, assinatura 4627) */
enum MLDSACore {
    static func pkLen(_ k: Int32) -> Int { 32 + 320 * Int(k) }
    static func sigLen(_ k: Int32) -> Int { k == 6 ? 3309 : 4627 }
    static func publicKey(_ k: Int32, _ seed: [UInt8]) throws -> [UInt8] {
        guard seed.count == 32 else { throw CryptoKitError.incorrectParameterSize }
        var pk = [UInt8](repeating: 0, count: pkLen(k))
        let r = seed.withUnsafeBufferPointer { s in pk.withUnsafeMutableBufferPointer { ckd_public(k, s.baseAddress, $0.baseAddress) } }
        guard r == 0 else { throw CryptoKitError.underlyingCoreCryptoError(error: -7) }
        return pk
    }
    static func fromSeed(_ k: Int32, _ seed: [UInt8], _ expected: [UInt8]?) throws -> [UInt8] {
        let pk = try publicKey(k, seed)
        if let e = expected, !mosConstantTimeEqual(e, pk) { throw CryptoKitError.unwrapFailure }
        return pk
    }
    static func fromIntegrityChecked(_ k: Int32, _ icr: [UInt8]) throws -> (seed: [UInt8], pk: [UInt8]) {
        guard icr.count == 64 else { throw CryptoKitError.incorrectParameterSize }
        let seed = Array(icr.prefix(32)), pk = try publicKey(k, seed)
        guard mosConstantTimeEqual(mosSHA3_256(pk), Array(icr.suffix(32))) else { throw CryptoKitError.unwrapFailure }
        return (seed, pk)
    }
    static func sign(_ k: Int32, _ seed: [UInt8], _ m: [UInt8], _ ctx: [UInt8]) throws -> Data {
        guard ctx.count <= 255 else { throw CryptoKitError.underlyingCoreCryptoError(error: -7) }
        let rnd = drandom(32)
        var sig = [UInt8](repeating: 0, count: sigLen(k))
        let r = seed.withUnsafeBufferPointer { s in m.withUnsafeBufferPointer { mm in ctx.withUnsafeBufferPointer { c in rnd.withUnsafeBufferPointer { rr in sig.withUnsafeMutableBufferPointer { o in
            ckd_sign(k, s.baseAddress, mm.baseAddress, mm.count, c.baseAddress, c.count, rr.baseAddress, o.baseAddress) } } } } }
        guard r == 0 else { throw CryptoKitError.underlyingCoreCryptoError(error: -7) }
        return Data(sig)
    }
    static func verify(_ k: Int32, _ pk: [UInt8], _ sig: [UInt8], _ m: [UInt8], _ ctx: [UInt8]) -> Bool {
        guard ctx.count <= 255, sig.count == sigLen(k) else { return false }
        return pk.withUnsafeBufferPointer { p in m.withUnsafeBufferPointer { mm in ctx.withUnsafeBufferPointer { c in sig.withUnsafeBufferPointer { s in
            ckd_verify(k, p.baseAddress, p.count, mm.baseAddress, mm.count, c.baseAddress, c.count, s.baseAddress, s.count) == 0 } } } }
    }
}

public enum MLDSA65: Sendable {}
extension MLDSA65 {
    public struct PublicKey: Sendable {
        let b: [UInt8]
        init(_b: [UInt8]) { b = _b }
        public init<D: DataProtocol>(rawRepresentation: D) throws {
            let x = dbytes(rawRepresentation)
            guard x.count == MLDSACore.pkLen(6) else { throw CryptoKitError.underlyingCoreCryptoError(error: -7) }
            b = x
        }
        public var rawRepresentation: Data { Data(b) }
        public func isValidSignature<S: DataProtocol, D: DataProtocol>(_ signature: S, for data: D) -> Bool {
            MLDSACore.verify(6, b, dbytes(signature), dbytes(data), [])
        }
        public func isValidSignature<S: DataProtocol, D: DataProtocol, C: DataProtocol>(_ signature: S, for data: D, context: C) -> Bool {
            MLDSACore.verify(6, b, dbytes(signature), dbytes(data), dbytes(context))
        }
    }
    public struct PrivateKey: Sendable {
        let seed: [UInt8]
        let pk: [UInt8]
        public init() throws { seed = drandom(32); pk = try MLDSACore.publicKey(6, seed) }
        public init<D: DataProtocol>(seedRepresentation: D, publicKey: MLDSA65.PublicKey?) throws {
            let s = dbytes(seedRepresentation)
            pk = try MLDSACore.fromSeed(6, s, publicKey?.b)
            seed = s
        }
        public var seedRepresentation: Data { Data(seed) }
        public func signature<D: DataProtocol>(for data: D) throws -> Data { try MLDSACore.sign(6, seed, dbytes(data), []) }
        public func signature<D: DataProtocol, C: DataProtocol>(for data: D, context: C) throws -> Data {
            try MLDSACore.sign(6, seed, dbytes(data), dbytes(context))
        }
        public var publicKey: MLDSA65.PublicKey { PublicKey(_b: pk) }
        public init<D: DataProtocol>(integrityCheckedRepresentation: D) throws {
            (seed, pk) = try MLDSACore.fromIntegrityChecked(6, dbytes(integrityCheckedRepresentation))
        }
        public var integrityCheckedRepresentation: Data { Data(seed + mosSHA3_256(pk)) }
    }
}

public enum MLDSA87: Sendable {}
extension MLDSA87 {
    public struct PublicKey: Sendable {
        let b: [UInt8]
        init(_b: [UInt8]) { b = _b }
        public init<D: DataProtocol>(rawRepresentation: D) throws {
            let x = dbytes(rawRepresentation)
            guard x.count == MLDSACore.pkLen(8) else { throw CryptoKitError.underlyingCoreCryptoError(error: -7) }
            b = x
        }
        public var rawRepresentation: Data { Data(b) }
        public func isValidSignature<S: DataProtocol, D: DataProtocol>(_ signature: S, for data: D) -> Bool {
            MLDSACore.verify(8, b, dbytes(signature), dbytes(data), [])
        }
        public func isValidSignature<S: DataProtocol, D: DataProtocol, C: DataProtocol>(_ signature: S, for data: D, context: C) -> Bool {
            MLDSACore.verify(8, b, dbytes(signature), dbytes(data), dbytes(context))
        }
    }
    public struct PrivateKey: Sendable {
        let seed: [UInt8]
        let pk: [UInt8]
        public init() throws { seed = drandom(32); pk = try MLDSACore.publicKey(8, seed) }
        public init<D: DataProtocol>(seedRepresentation: D, publicKey: MLDSA87.PublicKey?) throws {
            let s = dbytes(seedRepresentation)
            pk = try MLDSACore.fromSeed(8, s, publicKey?.b)
            seed = s
        }
        public var seedRepresentation: Data { Data(seed) }
        public func signature<D: DataProtocol>(for data: D) throws -> Data { try MLDSACore.sign(8, seed, dbytes(data), []) }
        public func signature<D: DataProtocol, C: DataProtocol>(for data: D, context: C) throws -> Data {
            try MLDSACore.sign(8, seed, dbytes(data), dbytes(context))
        }
        public var publicKey: MLDSA87.PublicKey { PublicKey(_b: pk) }
        public init<D: DataProtocol>(integrityCheckedRepresentation: D) throws {
            (seed, pk) = try MLDSACore.fromIntegrityChecked(8, dbytes(integrityCheckedRepresentation))
        }
        public var integrityCheckedRepresentation: Data { Data(seed + mosSHA3_256(pk)) }
    }
}
