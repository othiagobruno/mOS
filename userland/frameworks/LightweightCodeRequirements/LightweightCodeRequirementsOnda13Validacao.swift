// mOS — LightweightCodeRequirements: a validação dos requisitos contra a assinatura que o mOS tem. Os fatos saem das
// funções do Security do libSystem (security.c, security_onda5.c, mach.c): SecCodeCopySigningInformation (identificador,
// Team ID, cdhash, flags do CodeDirectory, entitlements), SecStaticCodeCheckValidity/SecCodeCheckValidity (assinatura e
// categoria de validação, por requisitos de certificado), SecTaskGetCodeSignStatus (flags dinâmicas do processo) e o
// próprio Mach-O (plataforma do LC_BUILD_VERSION e se é executável principal). Como no macOS 27 (medido):
//   assinatura inválida  -> signatureIsValid false, requirementMatched false, failureReason = o OSStatus da validação
//   requisito não batido -> signatureIsValid true, requirementMatched false, failureReason errSecCSReqFailed (-67050)
//   flags                -> as do código têm de conter todas as pedidas
//   plataforma em disco  -> PlatformType nunca é satisfeito em disco (medido); no processo vale a do Mach-O
// O mOS não tem SIP: IsSIPProtected(true) nunca é satisfeito e IsSIPProtected(false) sempre é. O kernel do mOS não impõe
// requisitos de lançamento: Process.launchRequirement guarda o requisito, mas o NSTask do libSystem ainda não o confere.

import Foundation

// MARK: - funções C do libSystem

@_silgen_name("CFGetTypeID") private func _lcr_CFGetTypeID(_ o: UnsafeRawPointer) -> UInt
@_silgen_name("CFStringGetTypeID") private func _lcr_CFStringGetTypeID() -> UInt
@_silgen_name("CFDataGetTypeID") private func _lcr_CFDataGetTypeID() -> UInt
@_silgen_name("CFNumberGetTypeID") private func _lcr_CFNumberGetTypeID() -> UInt
@_silgen_name("CFBooleanGetTypeID") private func _lcr_CFBooleanGetTypeID() -> UInt
@_silgen_name("CFArrayGetTypeID") private func _lcr_CFArrayGetTypeID() -> UInt
@_silgen_name("CFDictionaryGetTypeID") private func _lcr_CFDictionaryGetTypeID() -> UInt
@_silgen_name("CFURLGetTypeID") private func _lcr_CFURLGetTypeID() -> UInt
@_silgen_name("CFStringCreateWithCString") private func _lcr_CFStringCreateWithCString(_ a: UnsafeRawPointer?, _ s: UnsafePointer<CChar>, _ enc: UInt32) -> UnsafeRawPointer?
@_silgen_name("CFStringGetLength") private func _lcr_CFStringGetLength(_ s: UnsafeRawPointer) -> Int
@_silgen_name("CFStringGetCString") private func _lcr_CFStringGetCString(_ s: UnsafeRawPointer, _ b: UnsafeMutablePointer<CChar>, _ n: Int, _ enc: UInt32) -> UInt8
@_silgen_name("CFDataGetLength") private func _lcr_CFDataGetLength(_ d: UnsafeRawPointer) -> Int
@_silgen_name("CFDataGetBytePtr") private func _lcr_CFDataGetBytePtr(_ d: UnsafeRawPointer) -> UnsafePointer<UInt8>?
@_silgen_name("CFNumberGetValue") private func _lcr_CFNumberGetValue(_ n: UnsafeRawPointer, _ t: Int, _ v: UnsafeMutableRawPointer) -> UInt8
@_silgen_name("CFBooleanGetValue") private func _lcr_CFBooleanGetValue(_ b: UnsafeRawPointer) -> UInt8
@_silgen_name("CFArrayGetCount") private func _lcr_CFArrayGetCount(_ a: UnsafeRawPointer) -> Int
@_silgen_name("CFArrayGetValueAtIndex") private func _lcr_CFArrayGetValueAtIndex(_ a: UnsafeRawPointer, _ i: Int) -> UnsafeRawPointer?
@_silgen_name("CFDictionaryGetCount") private func _lcr_CFDictionaryGetCount(_ d: UnsafeRawPointer) -> Int
@_silgen_name("CFDictionaryGetValue") private func _lcr_CFDictionaryGetValue(_ d: UnsafeRawPointer, _ k: UnsafeRawPointer) -> UnsafeRawPointer?
@_silgen_name("CFDictionaryGetKeysAndValues") private func _lcr_CFDictionaryGetKeysAndValues(_ d: UnsafeRawPointer, _ k: UnsafeMutablePointer<UnsafeRawPointer?>?, _ v: UnsafeMutablePointer<UnsafeRawPointer?>?)
@_silgen_name("CFURLGetFileSystemRepresentation") private func _lcr_CFURLGetFileSystemRepresentation(_ u: UnsafeRawPointer, _ r: UInt8, _ b: UnsafeMutablePointer<UInt8>, _ n: Int) -> UInt8
@_silgen_name("CFURLCreateFromFileSystemRepresentation") private func _lcr_CFURLCreateFromFileSystemRepresentation(_ a: UnsafeRawPointer?, _ p: UnsafePointer<UInt8>, _ n: Int, _ dir: UInt8) -> UnsafeRawPointer?
@_silgen_name("CFRelease") private func _lcr_CFRelease(_ o: UnsafeRawPointer)

@_silgen_name("SecCodeCopySigningInformation") private func _lcr_SecCodeCopySigningInformation(_ c: UnsafeRawPointer, _ f: UInt32, _ info: UnsafeMutablePointer<UnsafeRawPointer?>) -> Int32
@_silgen_name("SecStaticCodeCheckValidity") private func _lcr_SecStaticCodeCheckValidity(_ c: UnsafeRawPointer, _ f: UInt32, _ req: UnsafeRawPointer?) -> Int32
@_silgen_name("SecCodeCheckValidity") private func _lcr_SecCodeCheckValidity(_ c: UnsafeRawPointer, _ f: UInt32, _ req: UnsafeRawPointer?) -> Int32
@_silgen_name("SecCodeCopyStaticCode") private func _lcr_SecCodeCopyStaticCode(_ c: UnsafeRawPointer, _ f: UInt32, _ st: UnsafeMutablePointer<UnsafeRawPointer?>) -> Int32
@_silgen_name("SecStaticCodeCreateWithPath") private func _lcr_SecStaticCodeCreateWithPath(_ u: UnsafeRawPointer, _ f: UInt32, _ st: UnsafeMutablePointer<UnsafeRawPointer?>) -> Int32
@_silgen_name("SecRequirementCreateWithString") private func _lcr_SecRequirementCreateWithString(_ t: UnsafeRawPointer, _ f: UInt32, _ r: UnsafeMutablePointer<UnsafeRawPointer?>) -> Int32
@_silgen_name("SecTaskGetCodeSignStatus") private func _lcr_SecTaskGetCodeSignStatus(_ t: UnsafeRawPointer) -> UInt32
@_silgen_name("SecTaskCreateFromSelf") private func _lcr_SecTaskCreateFromSelf(_ a: UnsafeRawPointer?) -> UnsafeRawPointer?
@_silgen_name("SecTaskCopyTeamIdentifier") private func _lcr_SecTaskCopyTeamIdentifier(_ t: UnsafeRawPointer, _ e: UnsafeMutablePointer<UnsafeRawPointer?>?) -> UnsafeRawPointer?
@_silgen_name("proc_pidpath") private func _lcr_proc_pidpath(_ pid: Int32, _ b: UnsafeMutableRawPointer, _ n: UInt32) -> Int32
@_silgen_name("getpid") private func _lcr_getpid() -> Int32
@_silgen_name("open") private func _lcr_open(_ p: UnsafePointer<CChar>, _ f: Int32) -> Int32
@_silgen_name("pread") private func _lcr_pread(_ fd: Int32, _ b: UnsafeMutableRawPointer, _ n: Int, _ off: Int64) -> Int
@_silgen_name("close") private func _lcr_close(_ fd: Int32) -> Int32
@_silgen_name("CC_SHA256") private func _lcr_CC_SHA256(_ d: UnsafeRawPointer?, _ n: UInt32, _ md: UnsafeMutablePointer<UInt8>) -> UnsafeMutablePointer<UInt8>?
@_silgen_name("objc_getAssociatedObject") private func _lcr_objc_getAssociatedObject(_ o: UnsafeRawPointer, _ k: UnsafeRawPointer) -> UnsafeRawPointer?
@_silgen_name("objc_setAssociatedObject") private func _lcr_objc_setAssociatedObject(_ o: UnsafeRawPointer, _ k: UnsafeRawPointer, _ v: UnsafeRawPointer?, _ p: UInt)

private let errSecCSReqFailed: Int32 = -67050
private let errSecCSStaticCodeNotFound: Int32 = -67068
private let kCFStringEncodingUTF8: UInt32 = 0x08000100
private let kSecCSRequirementInformation: UInt32 = 1 << 2
private let kSecCSBasicValidateOnly: UInt32 = (1 << 1) | (1 << 2)
private let CS_VALID: Int64 = 0x1, CS_SIGNED: Int64 = 0x20000000

// MARK: - leitura de CF

/// valor de property list lido de um objeto CF (entitlements)
internal indirect enum _LCRPlist {
    case dict([(String, _LCRPlist)]), array([_LCRPlist]), string(String), int(Int64), bool(Bool), data(Data), other
}

private func _lcrString(_ o: UnsafeRawPointer?) -> String? {
    guard let o, _lcr_CFGetTypeID(o) == _lcr_CFStringGetTypeID() else { return nil }
    let n = _lcr_CFStringGetLength(o) * 4 + 1
    var b = [CChar](repeating: 0, count: n)
    guard _lcr_CFStringGetCString(o, &b, n, kCFStringEncodingUTF8) != 0 else { return nil }
    return String(cString: b)
}

private func _lcrData(_ o: UnsafeRawPointer?) -> Data? {
    guard let o, _lcr_CFGetTypeID(o) == _lcr_CFDataGetTypeID() else { return nil }
    let n = _lcr_CFDataGetLength(o)
    guard n > 0, let p = _lcr_CFDataGetBytePtr(o) else { return Data() }
    return Data(bytes: p, count: n)
}

private func _lcrInt(_ o: UnsafeRawPointer?) -> Int64? {
    guard let o, _lcr_CFGetTypeID(o) == _lcr_CFNumberGetTypeID() else { return nil }
    var v: Int64 = 0
    return _lcr_CFNumberGetValue(o, 4 /* kCFNumberSInt64Type */, &v) != 0 ? v : nil
}

private func _lcrPath(_ o: UnsafeRawPointer?) -> String? {
    guard let o, _lcr_CFGetTypeID(o) == _lcr_CFURLGetTypeID() else { return _lcrString(o) }
    var b = [UInt8](repeating: 0, count: 1025)
    guard _lcr_CFURLGetFileSystemRepresentation(o, 1, &b, 1024) != 0 else { return nil }
    return String(decoding: b.prefix { $0 != 0 }, as: UTF8.self)
}

private func _lcrPlist(_ o: UnsafeRawPointer?, depth: Int = 0) -> _LCRPlist {
    guard let o, depth < 32 else { return .other }
    let t = _lcr_CFGetTypeID(o)
    if t == _lcr_CFStringGetTypeID() { return _lcrString(o).map { .string($0) } ?? .other }
    if t == _lcr_CFBooleanGetTypeID() { return .bool(_lcr_CFBooleanGetValue(o) != 0) }
    if t == _lcr_CFNumberGetTypeID() { return _lcrInt(o).map { .int($0) } ?? .other }
    if t == _lcr_CFDataGetTypeID() { return _lcrData(o).map { .data($0) } ?? .other }
    if t == _lcr_CFArrayGetTypeID() {
        return .array((0..<_lcr_CFArrayGetCount(o)).map { _lcrPlist(_lcr_CFArrayGetValueAtIndex(o, $0), depth: depth + 1) })
    }
    if t == _lcr_CFDictionaryGetTypeID() {
        let n = _lcr_CFDictionaryGetCount(o)
        var ks = [UnsafeRawPointer?](repeating: nil, count: n), vs = [UnsafeRawPointer?](repeating: nil, count: n)
        _lcr_CFDictionaryGetKeysAndValues(o, &ks, &vs)
        var out: [(String, _LCRPlist)] = []
        for i in 0..<n { if let k = _lcrString(ks[i]) { out.append((k, _lcrPlist(vs[i], depth: depth + 1))) } }
        return .dict(out)
    }
    return .other
}

private func _lcrCFString(_ s: String) -> UnsafeRawPointer? { s.withCString { _lcr_CFStringCreateWithCString(nil, $0, kCFStringEncodingUTF8) } }

private func _lcrGet(_ d: UnsafeRawPointer, _ k: String) -> UnsafeRawPointer? {
    guard let key = _lcrCFString(k) else { return nil }
    defer { _lcr_CFRelease(key) }
    return _lcr_CFDictionaryGetValue(d, key)
}

// MARK: - fatos de um código

internal struct _LCRFacts {
    var identifier: String?, team: String?, cdhash: Data?, flags: Int64?, entitlements: _LCRPlist?
    var infoPlistHash: Data?, platform: Int64?, category: Int64 = 10, isMainBinary: Bool?, isInitProcess: Bool?
    var teamMatchesCurrent: Bool?, isSIPProtected = false
    /// a plataforma do binário em execução: o processo sempre tem a do Mach-O
    var platformOfProcess: Int64?
}

/// lê do Mach-O (fatia universal: a primeira) a plataforma (LC_BUILD_VERSION / LC_VERSION_MIN_*) e se é MH_EXECUTE
private func _lcrMachO(_ path: String) -> (platform: Int64?, isMain: Bool?) {
    let fd = path.withCString { _lcr_open($0, 0) }
    guard fd >= 0 else { return (nil, nil) }
    defer { _ = _lcr_close(fd) }
    var buf = [UInt8](repeating: 0, count: 65536)
    func rd(_ off: Int64) -> Int { buf.withUnsafeMutableBytes { _lcr_pread(fd, $0.baseAddress!, $0.count, off) } }
    var n = rd(0)
    guard n >= 32 else { return (nil, nil) }
    func be32(_ i: Int) -> UInt32 { UInt32(buf[i]) << 24 | UInt32(buf[i + 1]) << 16 | UInt32(buf[i + 2]) << 8 | UInt32(buf[i + 3]) }
    func le32(_ i: Int) -> UInt32 { UInt32(buf[i]) | UInt32(buf[i + 1]) << 8 | UInt32(buf[i + 2]) << 16 | UInt32(buf[i + 3]) << 24 }
    let magic = be32(0)
    if magic == 0xcafebabe || magic == 0xcafebabf {               // universal: a primeira fatia
        guard be32(4) > 0 else { return (nil, nil) }
        let off = magic == 0xcafebabe ? Int64(be32(16)) : Int64(be32(16)) << 32 | Int64(be32(20))
        n = rd(off)
        guard n >= 32 else { return (nil, nil) }
    }
    let m = le32(0)
    guard m == 0xfeedfacf || m == 0xfeedface else { return (nil, nil) }
    let hdr = m == 0xfeedfacf ? 32 : 28
    let isMain = le32(12) == 2                                    // MH_EXECUTE
    var p = hdr, platform: Int64? = nil
    for _ in 0..<le32(16) {
        guard p + 12 <= n else { break }
        let cmd = le32(p), size = Int(le32(p + 4))
        switch cmd {
        case 0x32: platform = Int64(le32(p + 8))                  // LC_BUILD_VERSION
        case 0x24: platform = platform ?? 1                       // LC_VERSION_MIN_MACOSX
        case 0x25: platform = platform ?? 2                       // LC_VERSION_MIN_IPHONEOS
        case 0x2f: platform = platform ?? 3                       // LC_VERSION_MIN_TVOS
        case 0x30: platform = platform ?? 4                       // LC_VERSION_MIN_WATCHOS
        default: break
        }
        guard size >= 8 else { break }
        p += size
    }
    return (platform, isMain)
}

/// SHA-256 do Info.plist do bundle (o mesmo arquivo que a entrada especial de Info.plist do CodeDirectory sela)
private func _lcrInfoPlistHash(_ exe: String) -> Data? {
    guard let r = exe.range(of: "/Contents/MacOS/", options: .backwards) else { return nil }
    let plist = String(exe[..<r.lowerBound]) + "/Contents/Info.plist"
    guard let d = FileManager.default.contents(atPath: plist) else { return nil }
    var md = [UInt8](repeating: 0, count: 32)
    _ = d.withUnsafeBytes { _lcr_CC_SHA256($0.baseAddress, UInt32($0.count), &md) }
    return Data(md)
}

/// a categoria de validação pelos requisitos de certificado do macOS (OIDs das extensões dos certificados da Apple)
private func _lcrCategory(_ staticCode: UnsafeRawPointer) -> Int64 {
    let tests: [(String, Int64)] = [
        ("anchor apple", 1),
        ("anchor apple generic and certificate leaf[field.1.2.840.113635.100.6.1.9]", 4),
        ("anchor apple generic and certificate leaf[field.1.2.840.113635.100.6.1.25.1]", 2),
        ("anchor apple generic and certificate 1[field.1.2.840.113635.100.6.2.6] and certificate leaf[field.1.2.840.113635.100.6.1.13]", 6),
        ("anchor apple generic and certificate leaf[field.1.2.840.113635.100.6.1.12]", 3),
        ("anchor apple generic and certificate leaf[field.1.2.840.113635.100.6.1.2]", 3),
    ]
    for (text, cat) in tests {
        guard let t = _lcrCFString(text) else { continue }
        var req: UnsafeRawPointer? = nil
        let r = _lcr_SecRequirementCreateWithString(t, 0, &req)
        _lcr_CFRelease(t)
        guard r == 0, let req else { continue }
        let ok = _lcr_SecStaticCodeCheckValidity(staticCode, kSecCSBasicValidateOnly, req) == 0
        _lcr_CFRelease(req)
        if ok { return cat }
    }
    return 10
}

private var _lcrSelfTeam: String? {
    guard let t = _lcr_SecTaskCreateFromSelf(nil) else { return nil }
    defer { _lcr_CFRelease(t) }
    guard let s = _lcr_SecTaskCopyTeamIdentifier(t, nil) else { return nil }
    defer { _lcr_CFRelease(s) }
    return _lcrString(s)
}

/// os fatos de disco de um SecStaticCode
private func _lcrStaticFacts(_ code: UnsafeRawPointer) -> _LCRFacts {
    var f = _LCRFacts()
    var info: UnsafeRawPointer? = nil
    guard _lcr_SecCodeCopySigningInformation(code, kSecCSRequirementInformation, &info) == 0, let d = info else { return f }
    defer { _lcr_CFRelease(d) }
    f.identifier = _lcrString(_lcrGet(d, "identifier"))
    f.team = _lcrString(_lcrGet(d, "teamid"))
    if let hs = _lcrGet(d, "cdhashes"), _lcr_CFGetTypeID(hs) == _lcr_CFArrayGetTypeID(), _lcr_CFArrayGetCount(hs) > 0 {
        f.cdhash = _lcrData(_lcr_CFArrayGetValueAtIndex(hs, 0))
    } else { f.cdhash = _lcrData(_lcrGet(d, "unique")) }
    f.flags = _lcrInt(_lcrGet(d, "flags"))
    if let e = _lcrGet(d, "entitlements-dict") { f.entitlements = _lcrPlist(e) }
    if let exe = _lcrPath(_lcrGet(d, "main-executable")) {
        let mo = _lcrMachO(exe)
        f.isMainBinary = mo.isMain
        f.infoPlistHash = _lcrInfoPlistHash(exe)
        f.category = f.identifier != nil ? _lcrCategory(code) : 10
        // em disco o macOS 27 não satisfaz PlatformType com valor nenhum (medido em ad hoc, /bin/ls, Calculator e Xcode)
        f.platform = nil
        if f.identifier != nil { f.teamMatchesCurrent = f.team != nil && f.team == _lcrSelfTeam }
        f.platformOfProcess = mo.platform
    }
    return f
}

// MARK: - avaliação

private func _lcrValue(_ f: _LCRFacts, _ key: String, process: Bool) -> _LCRScalar? {
    switch key {
    case _LCRKeys.teamIdentifier: return f.team.map { .string($0) }
    case _LCRKeys.signingIdentifier: return f.identifier.map { .string($0) }
    case _LCRKeys.cdhash: return f.cdhash.map { .data($0) }
    case _LCRKeys.infoPlistHash: return f.infoPlistHash.map { .data($0) }
    case _LCRKeys.platform: return (process ? f.platformOfProcess : f.platform).map { .int($0) }
    case _LCRKeys.validationCategory: return .int(f.category)
    case _LCRKeys.isMainBinary: return f.isMainBinary.map { .bool($0) }
    case _LCRKeys.isInitProcess: return f.isInitProcess.map { .bool($0) }
    case _LCRKeys.isSIPProtected: return .bool(f.isSIPProtected)
    case _LCRKeys.teamMatchesCurrent: return .bool(f.teamMatchesCurrent ?? false)
    case _LCRKeys.codeSigningFlags: return f.flags.map { .int($0) }
    default: return nil
    }
}

private func _lcrQuery(_ ops: [_LCRQueryOp], _ root: _LCRPlist?) -> Bool {
    guard let root else { return false }
    var cur: [_LCRPlist] = [root]
    func eq(_ v: _LCRPlist, _ a: _LCRScalar) -> Bool {
        switch (v, a) {
        case (.string(let x), .string(let y)): return x == y
        case (.int(let x), .int(let y)): return x == y
        case (.bool(let x), .bool(let y)): return x == y
        default: return false
        }
    }
    func pre(_ v: _LCRPlist, _ a: _LCRScalar) -> Bool {
        if case .string(let x) = v, case .string(let y) = a { return x.hasPrefix(y) }
        return false
    }
    /// "match" aceita o valor ou um elemento do array; "matchSingle" só o valor
    func any(_ v: _LCRPlist, _ t: (_LCRPlist) -> Bool) -> Bool {
        if t(v) { return true }
        if case .array(let xs) = v { return xs.contains(where: t) }
        return false
    }
    for op in ops {
        switch op.code {
        case _LCRQueryOp.key:
            guard case .string(let k) = op.arg else { return false }
            cur = cur.compactMap { if case .dict(let kv) = $0 { return kv.first { $0.0 == k }?.1 }; return nil }
        case _LCRQueryOp.keyPrefix:
            // medido no macOS 27: keyPrefix("com.apple.security.get-task-allow") acha a chave, keyPrefix("com.apple.security.")
            // não acha nada (nem seguido de match); o prefixo só casa a chave inteira
            guard case .string(let k) = op.arg else { return false }
            cur = cur.compactMap { if case .dict(let kv) = $0 { return kv.first { $0.0 == k }?.1 }; return nil }
        case _LCRQueryOp.elementAtIndex:
            guard case .int(let i) = op.arg else { return false }
            cur = cur.compactMap { if case .array(let xs) = $0, i >= 0, i < xs.count { return xs[Int(i)] }; return nil }
        case _LCRQueryOp.matchSingleString, _LCRQueryOp.matchSingleInt: cur = cur.filter { eq($0, op.arg) }
        case _LCRQueryOp.matchBool, _LCRQueryOp.matchString, _LCRQueryOp.matchInt: cur = cur.filter { any($0) { eq($0, op.arg) } }
        case _LCRQueryOp.matchPrefixSingle: cur = cur.filter { pre($0, op.arg) }
        case _LCRQueryOp.matchPrefix: cur = cur.filter { any($0) { pre($0, op.arg) } }
        case _LCRQueryOp.matchType:
            guard case .int(let t) = op.arg else { return false }
            cur = cur.filter { v in
                switch v {
                case .dict: return t == 1
                case .array: return t == 2
                case .int: return t == 3
                case .string: return t == 4
                case .bool: return t == 5
                default: return false
                }
            }
        default: return false                                    // operador desconhecido: não satisfaz
        }
        if cur.isEmpty { return false }
    }
    return !cur.isEmpty
}

internal func _lcrEval(_ n: _LCRNode, _ f: _LCRFacts, process: Bool) -> Bool {
    switch n {
    case .and(let c): return c.allSatisfy { _lcrEval($0, f, process: process) }
    case .or(let c): return c.contains { _lcrEval($0, f, process: process) }
    case .entitlements(let ops): return _lcrQuery(ops, f.entitlements)
    case .fact(let k, let m):
        guard let v = _lcrValue(f, k, process: process) else { return false }
        switch m {
        case .equal(let x): return v == x
        case .oneOf(let xs): return xs.contains(v)
        case .flags(let want):
            guard case .int(let have) = v else { return false }
            return have & want == want
        }
    }
}

// MARK: - resultado e funções públicas

public struct ValidationResult {
    public let signatureIsValid: Bool
    public let requirementMatched: Bool
    public let failureReason: Int32                // OSStatus
    internal init(valid: Bool, matched: Bool, reason: Int32) {
        signatureIsValid = valid
        requirementMatched = matched
        failureReason = reason
    }
}

private func _lcrResult(status: Int32, _ node: _LCRNode, _ facts: () -> _LCRFacts, process: Bool) -> ValidationResult {
    guard status == 0 else { return ValidationResult(valid: false, matched: false, reason: status) }
    let ok = _lcrEval(node, facts(), process: process)
    return ValidationResult(valid: true, matched: ok, reason: ok ? 0 : errSecCSReqFailed)
}

private func _lcrPtr(_ o: AnyObject) -> UnsafeRawPointer { UnsafeRawPointer(Unmanaged.passUnretained(o).toOpaque()) }

public func SecStaticCodeCheckValidityWithOnDiskRequirement(code: SecStaticCode, flags: SecCSFlags, requirement: OnDiskCodeRequirement) -> ValidationResult {
    let c = _lcrPtr(code)
    return _lcrResult(status: _lcr_SecStaticCodeCheckValidity(c, flags.rawValue, nil), requirement.node, { _lcrStaticFacts(c) }, process: false)
}

public func SecCodeCheckValidityWithOnDiskRequirement(code: SecCode, flags: SecCSFlags, requirement: OnDiskCodeRequirement) -> ValidationResult {
    var st: UnsafeRawPointer? = nil
    guard _lcr_SecCodeCopyStaticCode(_lcrPtr(code), 0, &st) == 0, let s = st else {
        return ValidationResult(valid: false, matched: false, reason: errSecCSStaticCodeNotFound)
    }
    defer { _lcr_CFRelease(s) }
    return _lcrResult(status: _lcr_SecStaticCodeCheckValidity(s, flags.rawValue, nil), requirement.node, { _lcrStaticFacts(s) }, process: false)
}

/// fatos de processo de um SecCode: os de disco do executável, com as flags dinâmicas (CS_VALID e CS_SIGNED quando a
/// validação passa; as do próprio processo pelo SecTask quando o código é o do próprio processo)
public func SecCodeCheckValidityWithProcessRequirement(code: SecCode, flags: SecCSFlags, requirement: ProcessCodeRequirement) -> ValidationResult {
    let c = _lcrPtr(code)
    let status = _lcr_SecCodeCheckValidity(c, flags.rawValue, nil)
    return _lcrResult(status: status, requirement.node, {
        var st: UnsafeRawPointer? = nil
        var f = _LCRFacts()
        if _lcr_SecCodeCopyStaticCode(c, 0, &st) == 0, let s = st { f = _lcrStaticFacts(s); _lcr_CFRelease(s) }
        let isSelf = _lcrString(c) == "mOS-code:self"
        if isSelf, let t = _lcr_SecTaskCreateFromSelf(nil) {
            f.flags = Int64(_lcr_SecTaskGetCodeSignStatus(t))
            _lcr_CFRelease(t)
            f.isInitProcess = _lcr_getpid() == 1
        } else {
            f.flags = (f.flags ?? 0) | CS_VALID | CS_SIGNED
            f.isInitProcess = false
        }
        return f
    }, process: true)
}

/// o pid de um SecTask do mOS: o SecTask é o CFString "mOS-sectask" (o próprio processo) ou "mOS-sectask:<pid>"
private func _lcrTaskPid(_ t: UnsafeRawPointer) -> Int32? {
    guard let s = _lcrString(t), s.hasPrefix("mOS-sectask") else { return nil }
    let rest = s.dropFirst(11)
    if rest.isEmpty { return _lcr_getpid() }
    guard rest.first == ":", let p = Int32(rest.dropFirst()) else { return nil }
    return p
}

public func SecTaskValidateForRequirement(task: SecTask, requirement: ProcessCodeRequirement) throws -> Bool {
    let t = _lcrPtr(task)
    guard let pid = _lcrTaskPid(t) else { throw ConstraintError.taskIsNoLongerValid }
    var pb = [UInt8](repeating: 0, count: 4096)
    guard _lcr_proc_pidpath(pid, &pb, 4096) > 0 else { throw ConstraintError.taskIsNoLongerValid }
    let status = Int64(_lcr_SecTaskGetCodeSignStatus(t))
    guard status & CS_VALID != 0 else { return false }          // assinatura dinâmica inválida: não satisfaz
    var f = _LCRFacts()
    let n = pb.firstIndex(of: 0) ?? pb.count
    if let url = pb.withUnsafeBufferPointer({ _lcr_CFURLCreateFromFileSystemRepresentation(nil, $0.baseAddress!, n, 0) }) {
        var st: UnsafeRawPointer? = nil
        if _lcr_SecStaticCodeCreateWithPath(url, 0, &st) == 0, let s = st { f = _lcrStaticFacts(s); _lcr_CFRelease(s) }
        _lcr_CFRelease(url)
    }
    f.flags = status
    f.isInitProcess = pid == 1
    return _lcrEval(requirement.node, f, process: true)
}

// MARK: - Process.launchRequirement

private final class _LCRLaunchBox {
    let value: LaunchCodeRequirement
    init(_ v: LaunchCodeRequirement) { value = v }
}
private var _lcrLaunchKey: UInt8 = 0

extension Process {
    /// o requisito que o processo lançado tem de satisfazer. Guardado no NSTask como objeto associado; o NSTask do
    /// libSystem ainda não o confere no lançamento (o kernel do mOS não tem restrições de lançamento)
    public var launchRequirement: LaunchCodeRequirement? {
        get {
            let o = _lcrPtr(self)
            return withUnsafePointer(to: &_lcrLaunchKey) { k in
                guard let v = _lcr_objc_getAssociatedObject(o, UnsafeRawPointer(k)) else { return nil }
                return Unmanaged<_LCRLaunchBox>.fromOpaque(v).takeUnretainedValue().value
            }
        }
        set(newRequirement) {
            let o = _lcrPtr(self)
            let box = newRequirement.map { _LCRLaunchBox($0) }
            withUnsafePointer(to: &_lcrLaunchKey) { k in
                _lcr_objc_setAssociatedObject(o, UnsafeRawPointer(k), box.map { UnsafeRawPointer(Unmanaged.passUnretained($0).toOpaque()) },
                                              1 /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */)
            }
            withExtendedLifetime(box) {}
        }
    }
}
