// mOS — CryptoKit: as APIs de RawSpan/MutableRawSpan/OutputRawSpan (macOS 27) e os acréscimos pequenos da API recente,
// com os nomes do CryptoKit da Apple: AEAD no lugar (ChaChaPoly e AES-GCM), nonces e chaves sobre spans, HMAC e HKDF sobre
// spans, CryptoKitError Equatable/Hashable, a descrição do HashedAuthenticationCode e o CorecryptoCurveType.
// Comportamento medido no macOS 27 (CryptoKit da Apple): a tag do seal(inPlace:) ocupa os 16 bytes livres do
// OutputRawSpan; tag de tamanho errado no open(inPlace:) dá authenticationFailure; chave de tamanho errado dá incorrectKeySize.
// Precisa de -enable-experimental-feature Lifetimes (swift-flags), como o CryptoKit da Apple.
import Foundation

@_silgen_name("mos_ck_aes_gcm_seal") private func cks_gcm_seal(_ k: UnsafePointer<UInt8>?, _ kl: Int, _ n: UnsafePointer<UInt8>?, _ a: UnsafePointer<UInt8>?, _ al: Int, _ i: UnsafePointer<UInt8>?, _ il: Int, _ o: UnsafeMutablePointer<UInt8>?, _ t: UnsafeMutablePointer<UInt8>) -> Int32
@_silgen_name("mos_ck_aes_gcm_open") private func cks_gcm_open(_ k: UnsafePointer<UInt8>?, _ kl: Int, _ n: UnsafePointer<UInt8>?, _ a: UnsafePointer<UInt8>?, _ al: Int, _ i: UnsafePointer<UInt8>?, _ il: Int, _ t: UnsafePointer<UInt8>?, _ o: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_chachapoly_seal") private func cks_cc_seal(_ k: UnsafePointer<UInt8>?, _ n: UnsafePointer<UInt8>?, _ a: UnsafePointer<UInt8>?, _ al: Int, _ i: UnsafePointer<UInt8>?, _ il: Int, _ o: UnsafeMutablePointer<UInt8>?, _ t: UnsafeMutablePointer<UInt8>) -> Int32
@_silgen_name("mos_ck_chachapoly_open") private func cks_cc_open(_ k: UnsafePointer<UInt8>?, _ n: UnsafePointer<UInt8>?, _ a: UnsafePointer<UInt8>?, _ al: Int, _ i: UnsafePointer<UInt8>?, _ il: Int, _ t: UnsafePointer<UInt8>?, _ o: UnsafeMutablePointer<UInt8>?) -> Int32
@_silgen_name("mos_ck_equal") private func cks_equal(_ a: UnsafeRawPointer?, _ b: UnsafeRawPointer?, _ n: Int) -> Int32

private func sbytes(_ s: RawSpan) -> [UInt8] { s.withUnsafeBytes { Array($0) } }
private func sbytes(_ s: RawSpan?) -> [UInt8]? { guard let s else { return nil }; return s.withUnsafeBytes { Array($0) } }
private func sbytes<D: DataProtocol>(_ d: D) -> [UInt8] { var a = [UInt8](); a.reserveCapacity(d.count); for r in d.regions { r.withUnsafeBytes { a.append(contentsOf: $0) } }; return a }
private func shex(_ b: [UInt8]) -> String {
    let h: [Character] = Array("0123456789abcdef")
    var s = ""
    for x in b { s.append(h[Int(x >> 4)]); s.append(h[Int(x & 15)]) }
    return s
}
private func sequal(_ a: [UInt8], _ b: [UInt8]) -> Bool {
    a.count == b.count && a.withUnsafeBytes { pa in b.withUnsafeBytes { pb in cks_equal(pa.baseAddress, pb.baseAddress, a.count) != 0 } }
}
/* lê a mensagem do span, roda o AEAD fora e devolve o resultado no mesmo span */
private func withMessage(_ m: inout MutableRawSpan, _ body: ([UInt8]) throws -> [UInt8]) rethrows {
    let inp = m.withUnsafeBytes { Array($0) }
    let out = try body(inp)
    m.withUnsafeMutableBytes { p in out.withUnsafeBytes { o in if o.count > 0 { p.copyMemory(from: o) } } }
}
private func appendAll(_ o: inout OutputRawSpan, _ b: [UInt8]) { for x in b { o.append(x) } }

// MARK: - erros

extension CryptoKitError: Equatable, Hashable {
    public static func == (a: CryptoKitError, b: CryptoKitError) -> Bool {
        switch (a, b) {
        case (.underlyingCoreCryptoError(let x), .underlyingCoreCryptoError(let y)): return x == y
        case (.incorrectKeySize, .incorrectKeySize), (.incorrectParameterSize, .incorrectParameterSize),
             (.authenticationFailure, .authenticationFailure), (.wrapFailure, .wrapFailure),
             (.unwrapFailure, .unwrapFailure), (.invalidParameter, .invalidParameter): return true
        default: return false
        }
    }
    public func hash(into hasher: inout Hasher) {
        switch self {
        case .incorrectKeySize: hasher.combine(0)
        case .incorrectParameterSize: hasher.combine(1)
        case .authenticationFailure: hasher.combine(2)
        case .underlyingCoreCryptoError(let e): hasher.combine(3); hasher.combine(e)
        case .wrapFailure: hasher.combine(4)
        case .unwrapFailure: hasher.combine(5)
        case .invalidParameter: hasher.combine(6)
        }
    }
    public var hashValue: Int { var h = Hasher(); hash(into: &h); return h.finalize() }
}

// MARK: - textos e igualdades

/* "HMAC with SHA256: <hex>", como o CryptoKit da Apple */
extension HashedAuthenticationCode {
    public var description: String { "HMAC with \(H.self): " + shex(b) }
}
extension SharedSecret {
    public static func == <D: DataProtocol>(lhs: SharedSecret, rhs: D) -> Bool { sequal(lhs.b, sbytes(rhs)) }
}
/* tipo opaco do corecrypto da Apple: público mas sem membros, e não Sendable */
public struct CorecryptoCurveType {}
@available(*, unavailable)
extension CorecryptoCurveType: Sendable {}

// MARK: - HashFunction

extension HashFunction {
    @inlinable static func hash(bufferPointer: UnsafeRawBufferPointer) -> Self.Digest {
        var hasher = Self()
        hasher.update(bufferPointer: bufferPointer)
        return hasher.finalize()
    }
    @inlinable public mutating func update(bytes: RawSpan) {
        bytes.withUnsafeBytes { self.update(bufferPointer: $0) }
    }
    @inlinable public static func hash(bytes: RawSpan) -> Self.Digest {
        var hasher = Self()
        hasher.update(bytes: bytes)
        return hasher.finalize()
    }
}

// MARK: - SymmetricKey

extension SymmetricKey {
    public var bytes: RawSpan {
        @_lifetime(borrow self) get { _overrideLifetime(b.span.bytes, borrowing: self) }
    }
    @inlinable public init(copying bytes: RawSpan) {
        self = bytes.withUnsafeBytes { SymmetricKey(data: $0) }
    }
    /* copia e apaga a origem */
    public init(copyingWithZeroing bytes: inout MutableRawSpan) {
        let x = bytes.withUnsafeBytes { Array($0) }
        bytes.withUnsafeMutableBytes { p in if p.count > 0 { p.initializeMemory(as: UInt8.self, repeating: 0) } }
        self.init(data: x)
    }
    /* o callback preenche exatamente size.bitCount / 8 bytes */
    public init<E: Error>(size: SymmetricKeySize, initializingWith callback: (inout OutputRawSpan) throws(E) -> Void) throws(E) {
        let n = size.bitCount / 8
        var a = [UInt8](repeating: 0, count: n)
        var err: E? = nil
        var filled = 0
        a.withUnsafeMutableBytes { p in
            var o = OutputRawSpan(buffer: p, initializedCount: 0)
            do throws(E) { try callback(&o) } catch { err = error }
            filled = o.finalize(for: p)
        }
        if let e = err { throw e }
        precondition(filled == n, "SymmetricKey(size:initializingWith:): o callback tem de preencher a chave inteira")
        self.init(data: a)
    }
}

// MARK: - nonces

extension AES.GCM.Nonce {
    /* como o init(data:): ao menos 12 bytes */
    public init(copying bytes: RawSpan) throws {
        try self.init(data: bytes.withUnsafeBytes { Array($0) })
    }
    public var bytes: RawSpan {
        @_lifetime(borrow self) _read { yield b.span.bytes }
    }
    public var count: Int { b.count }
}
extension ChaChaPoly.Nonce {
    /* exatamente 12 bytes */
    public init(copying bytes: RawSpan) throws {
        try self.init(data: bytes.withUnsafeBytes { Array($0) })
    }
    public var bytes: RawSpan {
        @_lifetime(borrow self) _read { yield b.span.bytes }
    }
    public var count: Int { b.count }
}

// MARK: - AEAD no lugar

extension ChaChaPoly {
    public static func seal(inPlace message: inout MutableRawSpan, using key: SymmetricKey, nonce: ChaChaPoly.Nonce, authenticating authenticatedData: RawSpan? = nil, tag: inout OutputRawSpan) throws {
        let k = key.b, n = nonce.b, a = sbytes(authenticatedData) ?? []
        guard k.count == 32 else { throw CryptoKitError.incorrectKeySize }
        precondition(tag.freeCapacity == 16, "ChaChaPoly.seal(inPlace:): a tag ocupa 16 bytes")
        var t = [UInt8](repeating: 0, count: 16)
        try withMessage(&message) { m in
            var ct = [UInt8](repeating: 0, count: m.count)
            let r = k.withUnsafeBufferPointer { kk in n.withUnsafeBufferPointer { nn in a.withUnsafeBufferPointer { aa in m.withUnsafeBufferPointer { mm in ct.withUnsafeMutableBufferPointer { cc in t.withUnsafeMutableBufferPointer { tt in
                cks_cc_seal(kk.baseAddress, nn.baseAddress, aa.baseAddress, aa.count, mm.baseAddress, mm.count, cc.baseAddress, tt.baseAddress!) } } } } } }
            guard r == 0 else { throw CryptoKitError.underlyingCoreCryptoError(error: r) }
            return ct
        }
        appendAll(&tag, t)
    }
    public static func open(inPlace message: inout MutableRawSpan, using key: SymmetricKey, nonce: ChaChaPoly.Nonce, authenticating authenticatedData: RawSpan? = nil, tag: RawSpan) throws {
        let k = key.b, n = nonce.b, a = sbytes(authenticatedData) ?? [], t = sbytes(tag)
        guard k.count == 32 else { throw CryptoKitError.incorrectKeySize }
        guard t.count == 16 else { throw CryptoKitError.authenticationFailure }
        try withMessage(&message) { c in
            var p = [UInt8](repeating: 0, count: c.count)
            let r = k.withUnsafeBufferPointer { kk in n.withUnsafeBufferPointer { nn in a.withUnsafeBufferPointer { aa in c.withUnsafeBufferPointer { cc in t.withUnsafeBufferPointer { tt in p.withUnsafeMutableBufferPointer { pp in
                cks_cc_open(kk.baseAddress, nn.baseAddress, aa.baseAddress, aa.count, cc.baseAddress, cc.count, tt.baseAddress, pp.baseAddress) } } } } } }
            guard r == 0 else { throw CryptoKitError.authenticationFailure }
            return p
        }
    }
}
extension AES.GCM {
    /* o núcleo do libSystem só faz o nonce de 12 bytes; outro tamanho dá incorrectParameterSize, como o seal(_:) deste framework */
    public static func seal(inPlace message: inout MutableRawSpan, using key: SymmetricKey, nonce: AES.GCM.Nonce, authenticating authenticatedData: RawSpan? = nil, tag: inout OutputRawSpan) throws {
        let k = key.b, n = nonce.b, a = sbytes(authenticatedData) ?? []
        guard [16, 24, 32].contains(k.count) else { throw CryptoKitError.incorrectKeySize }
        guard n.count == 12 else { throw CryptoKitError.incorrectParameterSize }
        precondition(tag.freeCapacity == 16, "AES.GCM.seal(inPlace:): a tag ocupa 16 bytes")
        var t = [UInt8](repeating: 0, count: 16)
        try withMessage(&message) { m in
            var ct = [UInt8](repeating: 0, count: m.count)
            let r = k.withUnsafeBufferPointer { kk in n.withUnsafeBufferPointer { nn in a.withUnsafeBufferPointer { aa in m.withUnsafeBufferPointer { mm in ct.withUnsafeMutableBufferPointer { cc in t.withUnsafeMutableBufferPointer { tt in
                cks_gcm_seal(kk.baseAddress, kk.count, nn.baseAddress, aa.baseAddress, aa.count, mm.baseAddress, mm.count, cc.baseAddress, tt.baseAddress!) } } } } } }
            guard r == 0 else { throw CryptoKitError.underlyingCoreCryptoError(error: r) }
            return ct
        }
        appendAll(&tag, t)
    }
    public static func open(inPlace message: inout MutableRawSpan, using key: SymmetricKey, nonce: AES.GCM.Nonce, authenticating authenticatedData: RawSpan? = nil, tag: RawSpan) throws {
        let k = key.b, n = nonce.b, a = sbytes(authenticatedData) ?? [], t = sbytes(tag)
        guard [16, 24, 32].contains(k.count) else { throw CryptoKitError.incorrectKeySize }
        guard n.count == 12 else { throw CryptoKitError.incorrectParameterSize }
        guard t.count == 16 else { throw CryptoKitError.authenticationFailure }
        try withMessage(&message) { c in
            var p = [UInt8](repeating: 0, count: c.count)
            let r = k.withUnsafeBufferPointer { kk in n.withUnsafeBufferPointer { nn in a.withUnsafeBufferPointer { aa in c.withUnsafeBufferPointer { cc in t.withUnsafeBufferPointer { tt in p.withUnsafeMutableBufferPointer { pp in
                cks_gcm_open(kk.baseAddress, kk.count, nn.baseAddress, aa.baseAddress, aa.count, cc.baseAddress, cc.count, tt.baseAddress, pp.baseAddress) } } } } } }
            guard r == 0 else { throw CryptoKitError.authenticationFailure }
            return p
        }
    }
}

// MARK: - HMAC e HKDF sobre spans

extension HMAC {
    public mutating func update(bytes: RawSpan) { bytes.withUnsafeBytes { update(bufferPointer: $0) } }
    mutating func update(bufferPointer: UnsafeRawBufferPointer) { inner.update(bufferPointer: bufferPointer) }
    public static func authenticationCode(for data: RawSpan, using key: SymmetricKey) -> HMAC<H>.MAC {
        var h = HMAC(key: key)
        h.update(bytes: data)
        return h.finalize()
    }
    public static func isValidAuthenticationCode(_ mac: HMAC<H>.MAC, authenticating bufferPointer: UnsafeRawBufferPointer, using key: SymmetricKey) -> Bool {
        var h = HMAC(key: key)
        h.update(bufferPointer: bufferPointer)
        return sequal(h.finalize().b, mac.b)
    }
    @usableFromInline
    static func isValidAuthenticationCode<D: DataProtocol>(_ authenticationCode: any ContiguousBytes, authenticating authenticatedData: D, using key: SymmetricKey) -> Bool {
        let want = authenticationCode.withUnsafeBytes { Array($0) }
        var h = HMAC(key: key)
        h.update(data: authenticatedData)
        return sequal(h.finalize().b, want)
    }
}
extension HKDF {
    /* sal ausente = hashLen zeros (RFC 5869), igual ao sal vazio no HMAC */
    public static func extract(inputKeyMaterial: SymmetricKey, salt: RawSpan?) -> HashedAuthenticationCode<H> {
        extract(inputKeyMaterial: inputKeyMaterial, salt: sbytes(salt))
    }
    public static func expand(pseudoRandomKey prk: RawSpan, info: RawSpan?, into output: inout OutputRawSpan) {
        let k = expand(pseudoRandomKey: sbytes(prk), info: sbytes(info), outputByteCount: output.freeCapacity)
        appendAll(&output, k.b)
    }
    public static func deriveKey(inputKeyMaterial: SymmetricKey, salt: RawSpan? = nil, info: RawSpan? = nil, output outputKey: inout OutputRawSpan) {
        let prk = extract(inputKeyMaterial: inputKeyMaterial, salt: sbytes(salt))
        let k = expand(pseudoRandomKey: prk, info: sbytes(info), outputByteCount: outputKey.freeCapacity)
        appendAll(&outputKey, k.b)
    }
    public static func deriveKey<Salt: DataProtocol>(inputKeyMaterial: SymmetricKey, salt: Salt, outputByteCount: Int) -> SymmetricKey {
        deriveKey(inputKeyMaterial: inputKeyMaterial, salt: salt, info: [UInt8](), outputByteCount: outputByteCount)
    }
}
