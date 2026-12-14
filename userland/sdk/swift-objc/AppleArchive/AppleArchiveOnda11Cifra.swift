// mOS — overlay Swift do AppleArchive, parte 4: ArchiveEncryptionContext (o contexto do AppleEncryptedArchive) sobre os
// campos do AEAContext do libSystem do mOS, com os perfis, os modos, os padrões e as regras medidos no macOS 27.2
// (preenchimento 0, 1 ou >= 16; bloco entre 16 KiB e 256 MiB; senha de 20 a 256 bytes só no perfil scrypt; um valor
// recusado num setter para o programa, como lá). Ler o contexto de um fluxo traz o perfil e os dados de autenticação do
// prólogo "AEA1".
// Fora daqui: a cifra e a assinatura do AEA. O formato do contêiner cifrado não é público, então os fluxos de
// cifra/decifra devolvem nil, sign lança ArchiveError.invalidValue e decryptAttributes devolve false.

import CryptoKit
import Foundation

public class ArchiveEncryptionContext: _AAObjectWrapper<AEAContextTraits> {
  public init(profile: ArchiveEncryptionContext.Profile, compressionAlgorithm: ArchiveCompression, compressionBlockSize: Int = 1 << 20) {
    guard let c = AEAContextCreateWithProfile(profile.rawValue) else { preconditionFailure("perfil AEA desconhecido: \(profile.rawValue)") }
    precondition(AEAContextSetFieldUInt(c, 3, UInt64(compressionAlgorithm.rawValue)) == 0, "algoritmo de compressão inválido")
    _ = AEAContextSetFieldUInt(c, 4, UInt64(Swift.max(compressionBlockSize, 0)))
    super.init(object: c, owned: true)
  }

  public init?(from stream: ArchiveByteStream) {
    guard let s = stream.aaObject, let c = AEAContextCreateWithEncryptedStream(s) else { return nil }
    super.init(object: c, owned: true)
  }

  private func _u(_ f: UInt32) -> UInt64 {
    let v = AEAContextGetFieldUInt(aaObject, f)
    return v == UInt64.max ? 0 : v
  }

  private func _blob(_ f: UInt32) -> Data? {
    var n = 0
    guard AEAContextGetFieldBlob(aaObject, f, 0, 0, nil, &n) == 0, n > 0 else { return nil }
    var d = Data(count: n)
    let r = d.withUnsafeMutableBytes { AEAContextGetFieldBlob(aaObject, f, 0, n, $0.bindMemory(to: UInt8.self).baseAddress, nil) }
    return r == 0 ? d : nil
  }

  @discardableResult
  private func _setBlob(_ f: UInt32, _ d: Data?, rep: UInt32 = 0) -> Bool {
    guard let d, !d.isEmpty else { return AEAContextSetFieldBlob(aaObject, f, rep, nil, 0) == 0 }
    return d.withUnsafeBytes { AEAContextSetFieldBlob(aaObject, f, rep, $0.bindMemory(to: UInt8.self).baseAddress, d.count) } == 0
  }

  private func _key(_ f: UInt32) -> SymmetricKey? { _blob(f).map { SymmetricKey(data: $0) } }

  private func _setKey(_ f: UInt32, _ k: SymmetricKey?) -> Bool {
    guard let k else { return _setBlob(f, nil) }
    return _setBlob(f, k.withUnsafeBytes { Data($0) })
  }

  public var profile: ArchiveEncryptionContext.Profile { Profile(rawValue: UInt32(truncatingIfNeeded: _u(0))) }

  public var signatureMode: ArchiveEncryptionContext.SignatureMode {
    switch profile.rawValue {
    case 0, 2, 4: return .ecdsa_p256
    default: return .none
    }
  }

  public var encryptionMode: ArchiveEncryptionContext.EncryptionMode {
    switch profile.rawValue {
    case 1, 2: return .symmetric
    case 3, 4: return .ecdhe_p256
    case 5: return .scrypt
    default: return .none
    }
  }

  public var paddingSize: Int {
    get { Int(truncatingIfNeeded: _u(1)) }
    set(value) {
      precondition(value >= 0 && AEAContextSetFieldUInt(aaObject, 1, UInt64(value)) == 0, "tamanho de preenchimento inválido: \(value)")
    }
  }

  public var checksumMode: ArchiveEncryptionContext.ChecksumMode {
    get { ChecksumMode(rawValue: UInt32(truncatingIfNeeded: _u(2))) }
    set(value) { precondition(AEAContextSetFieldUInt(aaObject, 2, UInt64(value.rawValue)) == 0, "modo de checksum inválido") }
  }

  public var compressionAlgorithm: ArchiveCompression {
    get { ArchiveCompression(rawValue: UInt32(truncatingIfNeeded: _u(3))) }
    set(value) { precondition(AEAContextSetFieldUInt(aaObject, 3, UInt64(value.rawValue)) == 0, "algoritmo de compressão inválido") }
  }

  public var compressionBlockSize: Int {
    get { Int(truncatingIfNeeded: _u(4)) }
    set(value) { _ = AEAContextSetFieldUInt(aaObject, 4, UInt64(Swift.max(value, 0))) }
  }

  public var rawSize: Int { Int(truncatingIfNeeded: _u(13)) }
  public var containerSize: Int { Int(truncatingIfNeeded: _u(14)) }

  public var symmetricKey: SymmetricKey? {
    get { _key(9) }
    set(key) { precondition(_setKey(9, key), "chave simétrica inválida") }
  }

  public var password: String? {
    get { _blob(19).map { String(decoding: $0, as: UTF8.self) } }
    set(s) { precondition(_setBlob(19, s.map { Data($0.utf8) }), "senha inválida para este perfil") }
  }

  public func generateSymmetricKey() throws -> SymmetricKey {
    guard AEAContextGenerateFieldBlob(aaObject, 9) == 0, let k = _key(9) else { throw ArchiveError.invalidValue }
    return k
  }

  public func generatePassword() throws -> String {
    guard AEAContextGenerateFieldBlob(aaObject, 19) == 0, let p = password else { throw ArchiveError.invalidValue }
    return p
  }

  public func setSymmetricKey(_ key: SymmetricKey) throws {
    if key.bitCount == 0 || !_setKey(9, key) { throw ArchiveError.invalidValue }
  }

  public func setPassword(_ password: String) throws {
    if password.isEmpty || !_setBlob(19, Data(password.utf8)) { throw ArchiveError.invalidValue }
  }

  public func setSigningPublicKey(_ key: P256.Signing.PublicKey) throws {
    if !_setBlob(7, key.x963Representation, rep: 1) { throw ArchiveError.invalidValue }
  }

  public func setSigningPrivateKey(_ key: P256.Signing.PrivateKey) throws {
    if !_setBlob(8, key.x963Representation, rep: 1) { throw ArchiveError.invalidValue }
  }

  public func setRecipientPublicKey(_ key: P256.KeyAgreement.PublicKey) throws {
    if !_setBlob(10, key.x963Representation, rep: 1) { throw ArchiveError.invalidValue }
  }

  public func setRecipientPrivateKey(_ key: P256.KeyAgreement.PrivateKey) throws {
    if !_setBlob(11, key.x963Representation, rep: 1) { throw ArchiveError.invalidValue }
  }

  /// Vazio conta como ausente (no macOS, gravar Data() e ler de volta dá nil).
  public var authData: Data? {
    get { _blob(5) }
    set(data) { _setBlob(5, data) }
  }

  public var archiveIdentifier: Data? { _blob(18) }

  public var signatureEncryptionKey: SymmetricKey? {
    get { _key(12) }
    set(key) { precondition(_setKey(12, key), "chave inválida") }
  }

  public var mainKey: SymmetricKey? {
    get { _key(6) }
    set(key) { precondition(_setKey(6, key), "chave inválida") }
  }

  deinit {}
}

extension ArchiveEncryptionContext {
  public static func sign(encryptedStream: ArchiveByteStream, encryptionContext context: ArchiveEncryptionContext) throws {
    throw ArchiveError.invalidValue
  }
}

extension ArchiveEncryptionContext {
  /// Sem o cabeçalho cifrado decifrado não há atributos a ler: false, como num contexto novo no macOS.
  public func decryptAttributes() -> Bool { false }
}

extension ArchiveByteStream {
  public static func encryptionStream(writingTo encryptedStream: ArchiveByteStream, encryptionContext context: ArchiveEncryptionContext,
                                      flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveByteStream? { nil }

  public static func encryptionStream(appendingTo encryptedStream: ArchiveByteStream, encryptionContext context: ArchiveEncryptionContext,
                                      flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveByteStream? { nil }

  public static func decryptionStream(readingFrom encryptedStream: ArchiveByteStream, encryptionContext context: ArchiveEncryptionContext,
                                      flags: ArchiveFlags = [], threadCount: Int = 0) -> ArchiveByteStream? { nil }

  public static func randomAccessDecryptionStream(readingFrom encryptedStream: ArchiveByteStream, encryptionContext context: ArchiveEncryptionContext,
                                                  allocationLimit: Int = Int.max, flags: ArchiveFlags = [],
                                                  threadCount: Int = 0) -> ArchiveByteStream? { nil }
}

extension ArchiveByteStream {
  /// Fecha o fluxo. Só um fluxo de cifra atualizaria o contexto (tamanhos, identificador), e eles não existem aqui.
  public func close(updatingContext context: ArchiveEncryptionContext) throws { try close() }
}

extension ArchiveEncryptionContext {
  public struct Profile: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let hkdf_sha256_hmac__none__ecdsa_p256 = Profile(rawValue: 0)
    public static let hkdf_sha256_aesctr_hmac__symmetric__none = Profile(rawValue: 1)
    public static let hkdf_sha256_aesctr_hmac__symmetric__ecdsa_p256 = Profile(rawValue: 2)
    public static let hkdf_sha256_aesctr_hmac__ecdhe_p256__none = Profile(rawValue: 3)
    public static let hkdf_sha256_aesctr_hmac__ecdhe_p256__ecdsa_p256 = Profile(rawValue: 4)
    public static let hkdf_sha256_aesctr_hmac__scrypt__none = Profile(rawValue: 5)

    public var rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 0: return "hkdf_sha256_hmac__none__ecdsa_p256"
      case 1: return "hkdf_sha256_aesctr_hmac__symmetric__none"
      case 2: return "hkdf_sha256_aesctr_hmac__symmetric__ecdsa_p256"
      case 3: return "hkdf_sha256_aesctr_hmac__ecdhe_p256__none"
      case 4: return "hkdf_sha256_aesctr_hmac__ecdhe_p256__ecdsa_p256"
      case 5: return "hkdf_sha256_aesctr_hmac__scrypt__none"
      default: return "???"
      }
    }

    public typealias RawValue = UInt32
  }

  public struct EncryptionMode: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let none = EncryptionMode(rawValue: 0)
    public static let symmetric = EncryptionMode(rawValue: 1)
    public static let ecdhe_p256 = EncryptionMode(rawValue: 2)
    public static let scrypt = EncryptionMode(rawValue: 3)

    public var rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 0: return "none"
      case 1: return "symmetric"
      case 2: return "ecdhe_p256"
      case 3: return "scrypt"
      default: return "???"
      }
    }

    public typealias RawValue = UInt32
  }

  public struct ChecksumMode: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let none = ChecksumMode(rawValue: 0)
    public static let murmurhash64 = ChecksumMode(rawValue: 1)
    public static let sha256 = ChecksumMode(rawValue: 2)

    public var rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 0: return "none"
      case 1: return "murmurhash64"
      case 2: return "sha256"
      default: return "???"
      }
    }

    public typealias RawValue = UInt32
  }

  public struct SignatureMode: Equatable, Hashable, RawRepresentable, CustomStringConvertible {
    public static let none = SignatureMode(rawValue: 0)
    public static let ecdsa_p256 = SignatureMode(rawValue: 1)

    public var rawValue: UInt32
    public init(rawValue: UInt32) { self.rawValue = rawValue }

    public var description: String {
      switch rawValue {
      case 0: return "none"
      case 1: return "ecdsa_p256"
      default: return "???"
      }
    }

    public typealias RawValue = UInt32
  }
}
