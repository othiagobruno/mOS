// mOS — CryptoKit: KEM (protocolos, ML-KEM-768/1024 do FIPS 203 e X-Wing ML-KEM-768+X25519) com os nomes do CryptoKit
// da Apple. A matemática é a do libSystem (userland/libsystem/cryptokit_pq_onda13.c), conferida no host contra o
// CryptoKit do macOS. A chave privada guarda só a semente, como a Apple (seedRepresentation de 64 bytes no ML-KEM e
// de 32 no X-Wing); integrityCheckedRepresentation = semente || SHA3-256(chave pública).
// Erros como os medidos no macOS 27: tamanho errado ou chave pública inválida dão underlyingCoreCryptoError(-7).
import Foundation

@_silgen_name("mos_ck_mlkem_public") private func ckk_mlkem_public(_ k: Int32, _ seed: UnsafePointer<UInt8>?, _ ek: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_mlkem_encaps") private func ckk_mlkem_encaps(_ k: Int32, _ ek: UnsafePointer<UInt8>?, _ m: UnsafePointer<UInt8>?, _ ct: UnsafeMutablePointer<UInt8>?, _ ss: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_mlkem_decaps") private func ckk_mlkem_decaps(_ k: Int32, _ seed: UnsafePointer<UInt8>?, _ ct: UnsafePointer<UInt8>?, _ ss: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_xwing_public") private func ckk_xwing_public(_ seed: UnsafePointer<UInt8>?, _ pk: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_xwing_encaps") private func ckk_xwing_encaps(_ pk: UnsafePointer<UInt8>?, _ eseed: UnsafePointer<UInt8>?, _ ct: UnsafeMutablePointer<UInt8>?, _ ss: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_xwing_decaps") private func ckk_xwing_decaps(_ seed: UnsafePointer<UInt8>?, _ ct: UnsafePointer<UInt8>?, _ ss: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_random") private func ckk_random(_ buf: UnsafeMutableRawPointer, _ n: Int)

private func kbytes<D: DataProtocol>(_ d: D) -> [UInt8] { var a = [UInt8](); a.reserveCapacity(d.count); for r in d.regions { r.withUnsafeBytes { a.append(contentsOf: $0) } }; return a }
private func kbytes<D: ContiguousBytes>(contiguous d: D) -> [UInt8] { d.withUnsafeBytes { Array($0) } }
private func krandom(_ n: Int) -> [UInt8] { var a = [UInt8](repeating: 0, count: n); a.withUnsafeMutableBytes { ckk_random($0.baseAddress!, n) }; return a }
/* o erro que o corecrypto da Apple devolve para entrada de tamanho ou formato inválido */
private var kErr: CryptoKitError { .underlyingCoreCryptoError(error: -7) }

// MARK: - protocolos

public enum KEM: Sendable {
    public struct EncapsulationResult: Sendable {
        public let sharedSecret: SymmetricKey
        public let encapsulated: Data
        public init(sharedSecret: SymmetricKey, encapsulated: Data) { self.sharedSecret = sharedSecret; self.encapsulated = encapsulated }
    }
}
extension KEM {
    public enum Errors: Error {
        case publicKeyMismatchDuringInitialization
        case invalidSeed
    }
}
public protocol KEMPublicKey: Sendable {
    func encapsulate() throws -> KEM.EncapsulationResult
}
public protocol KEMPrivateKey: Sendable {
    associatedtype PublicKey: KEMPublicKey
    static func generate() throws -> Self
    func decapsulate(_ encapsulated: Data) throws -> SymmetricKey
    var publicKey: Self.PublicKey { get }
}
public protocol KEMOneTimePrivateKey: Sendable, ~Copyable {
    associatedtype PublicKey: KEMPublicKey
    static func generate() throws -> Self
    consuming func decapsulate(_ encapsulated: Data) throws -> SymmetricKey
    var publicKey: Self.PublicKey { get }
}

// MARK: - núcleo comum do ML-KEM (k = 3 para o 768, k = 4 para o 1024)

enum MLKEMCore {
    static func pkLen(_ k: Int32) -> Int { 384 * Int(k) + 32 }
    static func ctLen(_ k: Int32) -> Int { k == 3 ? 1088 : 1568 }
    static func publicKey(_ k: Int32, _ seed: [UInt8]) throws -> [UInt8] {
        guard seed.count == 64 else { throw kErr }
        var pk = [UInt8](repeating: 0, count: pkLen(k))
        let r = seed.withUnsafeBufferPointer { s in pk.withUnsafeMutableBufferPointer { ckk_mlkem_public(k, s.baseAddress, $0.baseAddress) } }
        guard r == 0 else { throw kErr }
        return pk
    }
    static func encapsulate(_ k: Int32, _ pk: [UInt8]) throws -> KEM.EncapsulationResult {
        let m = krandom(32)
        var ct = [UInt8](repeating: 0, count: ctLen(k)), ss = [UInt8](repeating: 0, count: 32)
        let r = pk.withUnsafeBufferPointer { p in m.withUnsafeBufferPointer { mm in ct.withUnsafeMutableBufferPointer { c in ss.withUnsafeMutableBufferPointer { s in
            ckk_mlkem_encaps(k, p.baseAddress, mm.baseAddress, c.baseAddress, s.baseAddress) } } } }
        guard r == 0 else { throw kErr }      /* chave pública fora do módulo (FIPS 203, 7.2) */
        return KEM.EncapsulationResult(sharedSecret: SymmetricKey(data: ss), encapsulated: Data(ct))
    }
    static func decapsulate(_ k: Int32, _ seed: [UInt8], _ ct: [UInt8]) throws -> SymmetricKey {
        guard ct.count == ctLen(k) else { throw kErr }
        var ss = [UInt8](repeating: 0, count: 32)
        let r = seed.withUnsafeBufferPointer { s in ct.withUnsafeBufferPointer { c in ss.withUnsafeMutableBufferPointer { ckk_mlkem_decaps(k, s.baseAddress, c.baseAddress, $0.baseAddress) } } }
        guard r == 0 else { throw kErr }
        return SymmetricKey(data: ss)
    }
    /* semente + chave pública opcional: a chave dada tem de ser a da semente */
    static func fromSeed(_ k: Int32, _ seed: [UInt8], _ expected: [UInt8]?) throws -> [UInt8] {
        let pk = try publicKey(k, seed)
        if let e = expected, !mosConstantTimeEqual(e, pk) { throw KEM.Errors.publicKeyMismatchDuringInitialization }
        return pk
    }
    static func fromIntegrityChecked(_ k: Int32, _ icr: [UInt8]) throws -> (seed: [UInt8], pk: [UInt8]) {
        guard icr.count == 96 else { throw KEM.Errors.invalidSeed }
        let seed = Array(icr.prefix(64)), pk = try publicKey(k, seed)
        guard mosConstantTimeEqual(mosSHA3_256(pk), Array(icr.suffix(32))) else { throw KEM.Errors.publicKeyMismatchDuringInitialization }
        return (seed, pk)
    }
}

// MARK: - ML-KEM-768

public enum MLKEM768: Sendable {}
extension MLKEM768 {
    public struct PublicKey: KEMPublicKey, Sendable {
        let b: [UInt8]
        init(_b: [UInt8]) { b = _b }
        public init<D: DataProtocol>(rawRepresentation: D) throws {
            let x = kbytes(rawRepresentation)
            guard x.count == MLKEMCore.pkLen(3) else { throw kErr }
            b = x
        }
        public var rawRepresentation: Data { Data(b) }
        public func encapsulate() throws -> KEM.EncapsulationResult { try MLKEMCore.encapsulate(3, b) }
    }
    public struct PrivateKey: KEMPrivateKey {
        public typealias PublicKey = MLKEM768.PublicKey
        let seed: [UInt8]
        let pk: [UInt8]
        public static func generate() throws -> MLKEM768.PrivateKey { try MLKEM768.PrivateKey() }
        public init() throws { seed = krandom(64); pk = try MLKEMCore.publicKey(3, seed) }
        public init<D: DataProtocol>(seedRepresentation: D, publicKey: MLKEM768.PublicKey?) throws {
            let s = kbytes(seedRepresentation)
            pk = try MLKEMCore.fromSeed(3, s, publicKey?.b)
            seed = s
        }
        public var seedRepresentation: Data { Data(seed) }
        public func decapsulate<D: DataProtocol>(_ encapsulated: D) throws -> SymmetricKey { try MLKEMCore.decapsulate(3, seed, kbytes(encapsulated)) }
        public var publicKey: MLKEM768.PublicKey { PublicKey(_b: pk) }
        public init<D: DataProtocol>(integrityCheckedRepresentation: D) throws {
            (seed, pk) = try MLKEMCore.fromIntegrityChecked(3, kbytes(integrityCheckedRepresentation))
        }
        public var integrityCheckedRepresentation: Data { Data(seed + mosSHA3_256(pk)) }
    }
    /* chave de uso único: não copiável, e o decapsulate a consome */
    public struct OneTimePrivateKey: KEMOneTimePrivateKey, ~Copyable {
        public typealias PublicKey = MLKEM768.PublicKey
        let seed: [UInt8]
        let pk: [UInt8]
        public static func generate() throws -> MLKEM768.OneTimePrivateKey { try MLKEM768.OneTimePrivateKey() }
        public init() throws { seed = krandom(64); pk = try MLKEMCore.publicKey(3, seed) }
        public consuming func decapsulate<D: DataProtocol>(_ encapsulated: D) throws -> SymmetricKey { try MLKEMCore.decapsulate(3, seed, kbytes(encapsulated)) }
        public var publicKey: MLKEM768.PublicKey { PublicKey(_b: pk) }
    }
}

// MARK: - ML-KEM-1024

public enum MLKEM1024: Sendable {}
extension MLKEM1024 {
    public struct PublicKey: KEMPublicKey, Sendable {
        let b: [UInt8]
        init(_b: [UInt8]) { b = _b }
        public init<D: DataProtocol>(rawRepresentation: D) throws {
            let x = kbytes(rawRepresentation)
            guard x.count == MLKEMCore.pkLen(4) else { throw kErr }
            b = x
        }
        public var rawRepresentation: Data { Data(b) }
        public func encapsulate() throws -> KEM.EncapsulationResult { try MLKEMCore.encapsulate(4, b) }
    }
    public struct PrivateKey: KEMPrivateKey {
        public typealias PublicKey = MLKEM1024.PublicKey
        let seed: [UInt8]
        let pk: [UInt8]
        public static func generate() throws -> MLKEM1024.PrivateKey { try MLKEM1024.PrivateKey() }
        public init() throws { seed = krandom(64); pk = try MLKEMCore.publicKey(4, seed) }
        public init<D: DataProtocol>(seedRepresentation: D, publicKey: MLKEM1024.PublicKey?) throws {
            let s = kbytes(seedRepresentation)
            pk = try MLKEMCore.fromSeed(4, s, publicKey?.b)
            seed = s
        }
        public var seedRepresentation: Data { Data(seed) }
        public func decapsulate<D: DataProtocol>(_ encapsulated: D) throws -> SymmetricKey { try MLKEMCore.decapsulate(4, seed, kbytes(encapsulated)) }
        public var publicKey: MLKEM1024.PublicKey { PublicKey(_b: pk) }
        public init<D: DataProtocol>(integrityCheckedRepresentation: D) throws {
            (seed, pk) = try MLKEMCore.fromIntegrityChecked(4, kbytes(integrityCheckedRepresentation))
        }
        public var integrityCheckedRepresentation: Data { Data(seed + mosSHA3_256(pk)) }
    }
    public struct OneTimePrivateKey: KEMOneTimePrivateKey, ~Copyable {
        public typealias PublicKey = MLKEM1024.PublicKey
        let seed: [UInt8]
        let pk: [UInt8]
        public static func generate() throws -> MLKEM1024.OneTimePrivateKey { try MLKEM1024.OneTimePrivateKey() }
        public init() throws { seed = krandom(64); pk = try MLKEMCore.publicKey(4, seed) }
        public consuming func decapsulate<D: DataProtocol>(_ encapsulated: D) throws -> SymmetricKey { try MLKEMCore.decapsulate(4, seed, kbytes(encapsulated)) }
        public var publicKey: MLKEM1024.PublicKey { PublicKey(_b: pk) }
    }
}

// MARK: - X-Wing (ML-KEM-768 + X25519)

enum XWingCore {
    static func publicKey(_ seed: [UInt8]) throws -> [UInt8] {
        guard seed.count == 32 else { throw CryptoKitError.incorrectParameterSize }
        var pk = [UInt8](repeating: 0, count: 1216)
        let r = seed.withUnsafeBufferPointer { s in pk.withUnsafeMutableBufferPointer { ckk_xwing_public(s.baseAddress, $0.baseAddress) } }
        guard r == 0 else { throw kErr }
        return pk
    }
    static func encapsulate(_ pk: [UInt8]) throws -> KEM.EncapsulationResult {
        let e = krandom(64)
        var ct = [UInt8](repeating: 0, count: 1120), ss = [UInt8](repeating: 0, count: 32)
        let r = pk.withUnsafeBufferPointer { p in e.withUnsafeBufferPointer { ee in ct.withUnsafeMutableBufferPointer { c in ss.withUnsafeMutableBufferPointer { s in
            ckk_xwing_encaps(p.baseAddress, ee.baseAddress, c.baseAddress, s.baseAddress) } } } }
        guard r == 0 else { throw kErr }
        return KEM.EncapsulationResult(sharedSecret: SymmetricKey(data: ss), encapsulated: Data(ct))
    }
    static func decapsulate(_ seed: [UInt8], _ ct: [UInt8]) throws -> SymmetricKey {
        guard ct.count == 1120 else { throw kErr }
        var ss = [UInt8](repeating: 0, count: 32)
        let r = seed.withUnsafeBufferPointer { s in ct.withUnsafeBufferPointer { c in ss.withUnsafeMutableBufferPointer { ckk_xwing_decaps(s.baseAddress, c.baseAddress, $0.baseAddress) } } }
        guard r == 0 else { throw kErr }      /* X25519 com resultado todo zero */
        return SymmetricKey(data: ss)
    }
}

public enum XWingMLKEM768X25519: Sendable {}
extension XWingMLKEM768X25519 {
    public struct PublicKey: KEMPublicKey {
        let b: [UInt8]
        init(_b: [UInt8]) { b = _b }
        public init<D: ContiguousBytes>(rawRepresentation: D) throws {
            let x = kbytes(contiguous: rawRepresentation)
            guard x.count == 1216 else { throw kErr }
            b = x
        }
        public var rawRepresentation: Data { Data(b) }
        public func encapsulate() throws -> KEM.EncapsulationResult { try XWingCore.encapsulate(b) }
    }
    public struct PrivateKey: KEMPrivateKey {
        public typealias PublicKey = XWingMLKEM768X25519.PublicKey
        let seed: [UInt8]
        let pk: [UInt8]
        public var seedRepresentation: Data { Data(seed) }
        public var integrityCheckedRepresentation: Data { Data(seed + mosSHA3_256(pk)) }
        public static func generate() throws -> XWingMLKEM768X25519.PrivateKey { try XWingMLKEM768X25519.PrivateKey() }
        public func decapsulate(_ encapsulated: Data) throws -> SymmetricKey { try XWingCore.decapsulate(seed, [UInt8](encapsulated)) }
        public var publicKey: XWingMLKEM768X25519.PublicKey { PublicKey(_b: pk) }
        init(_seed: [UInt8], _pk: [UInt8]) { seed = _seed; pk = _pk }
    }
    public struct OneTimePrivateKey: KEMOneTimePrivateKey, ~Copyable {
        public typealias PublicKey = XWingMLKEM768X25519.PublicKey
        let seed: [UInt8]
        let pk: [UInt8]
        public static func generate() throws -> XWingMLKEM768X25519.OneTimePrivateKey {
            let s = krandom(32)
            return OneTimePrivateKey(seed: s, pk: try XWingCore.publicKey(s))
        }
        public consuming func decapsulate(_ encapsulated: Data) throws -> SymmetricKey { try XWingCore.decapsulate(seed, [UInt8](encapsulated)) }
        public var publicKey: XWingMLKEM768X25519.PublicKey { PublicKey(_b: pk) }
    }
}
extension XWingMLKEM768X25519.PrivateKey: HPKEKEMPrivateKeyGeneration {
    public init() throws {
        let s = krandom(32)
        self.init(_seed: s, _pk: try XWingCore.publicKey(s))
    }
    public init<D: DataProtocol>(seedRepresentation: D, publicKey: XWingMLKEM768X25519.PublicKey?) throws {
        let s = kbytes(seedRepresentation), p = try XWingCore.publicKey(s)
        if let e = publicKey, !mosConstantTimeEqual(e.b, p) { throw KEM.Errors.publicKeyMismatchDuringInitialization }
        self.init(_seed: s, _pk: p)
    }
    public init<D: DataProtocol>(integrityCheckedRepresentation: D) throws {
        let icr = kbytes(integrityCheckedRepresentation)
        guard icr.count == 64 else { throw CryptoKitError.incorrectParameterSize }
        let s = Array(icr.prefix(32)), p = try XWingCore.publicKey(s)
        guard mosConstantTimeEqual(mosSHA3_256(p), Array(icr.suffix(32))) else { throw KEM.Errors.publicKeyMismatchDuringInitialization }
        self.init(_seed: s, _pk: p)
    }
}
/* no HPKE a chave do X-Wing serializa crua (1216 bytes) e só vale com o KEM X-Wing */
extension XWingMLKEM768X25519.PublicKey: HPKEKEMPublicKey {
    public typealias EphemeralPrivateKey = XWingMLKEM768X25519.PrivateKey
    public init<D: ContiguousBytes>(_ serialization: D, kem: HPKE.KEM) throws {
        guard kem == .XWingMLKEM768X25519 else { throw HPKE.Errors.inconsistentCiphersuiteAndKey }
        try self.init(rawRepresentation: serialization)
    }
    public func hpkeRepresentation(kem: HPKE.KEM) throws -> Data {
        guard kem == .XWingMLKEM768X25519 else { throw HPKE.Errors.inconsistentCiphersuiteAndKey }
        return rawRepresentation
    }
    public typealias HPKEEphemeralPrivateKey = XWingMLKEM768X25519.PrivateKey
}
