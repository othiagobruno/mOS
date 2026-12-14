// mOS — LightweightCodeRequirements: os requisitos de código leves (LWCR) do macOS 14.4+, com a API Swift do framework
// da Apple. Este arquivo tem o modelo: as restrições (TeamIdentifier, SigningIdentifier, CodeDirectoryHash,
// EntitlementsQuery...), os construtores de resultado, allOf/anyOf e os três tipos de requisito (processo, lançamento e
// disco), com a mesma codificação Codable do macOS 27 (medida no Mac com JSONEncoder e PropertyListEncoder):
//   requisito      {"value": <nó>}  (o de lançamento leva também "constraintCategory": 0)
//   conjunção      {"key": "$and", "arrayKey": "$and-array", "value": [<nó>...]}  ($or / $or-array na disjunção)
//   fato           {"key": "team-identifier", "value": "ABC"}
//                  {"key": "...", "value": {"key": "$in", "valueArray": [...]}}
//                  {"key": "code-signing-flags", "value": {"key": "$flag-check", "valueSingle": N}}
//   entitlements   {"key": "entitlements", "operatorKey": "$query", "value": [[op, arg]...]}
// Regras medidas no macOS 27: a mesma chave duas vezes em qualquer ponto da árvore dá duplicateKey (entitlements pode
// repetir); converter um requisito cujo tipo não aceita uma das chaves dá unsupportedConstraintForRequirementType;
// decodificar algo fora da gramática dá malformedConstraint; a igualdade não depende da ordem dentro de $and/$or.
// A validação contra a assinatura fica em LightweightCodeRequirementsOnda13Validacao.swift.

import Foundation

// MARK: - modelo interno

/// valor escalar de um fato ou de um operador de entitlement
internal enum _LCRScalar: Hashable, Sendable {
    case string(String), int(Int64), bool(Bool), data(Data)

    var canon: String {
        switch self {
        case .string(let s): return "s" + String(s.utf8.count) + ":" + s
        case .int(let i): return "i" + String(i)
        case .bool(let b): return b ? "b1" : "b0"
        case .data(let d): return "d" + d.map { String($0, radix: 16) }.joined(separator: ".")
        }
    }
}

/// o tipo do valor que cada chave de fato aceita
internal enum _LCRKind { case string, int, bool, data, flags }

/// como um fato é comparado: igual, um entre vários ($in) ou todas as flags presentes ($flag-check)
internal enum _LCRMatch: Hashable, Sendable {
    case equal(_LCRScalar), oneOf([_LCRScalar]), flags(Int64)
}

/// um passo de consulta de entitlements: [código, argumento] (códigos medidos no macOS 27)
internal struct _LCRQueryOp: Hashable, Sendable {
    let code: Int64
    let arg: _LCRScalar
    static let key: Int64 = 1, elementAtIndex: Int64 = 2, matchSingleString: Int64 = 3, matchPrefixSingle: Int64 = 4,
               matchBool: Int64 = 5, matchString: Int64 = 6, matchSingleInt: Int64 = 7, matchPrefix: Int64 = 8,
               keyPrefix: Int64 = 9, matchInt: Int64 = 10, matchType: Int64 = 11
}

internal indirect enum _LCRNode: Sendable {
    case and([_LCRNode]), or([_LCRNode])
    case fact(String, _LCRMatch)
    case entitlements([_LCRQueryOp])

    /// forma canônica: os filhos de $and/$or ordenados, para a igualdade não depender da ordem
    var canon: String {
        switch self {
        case .and(let c): return "&(" + c.map(\.canon).sorted().joined(separator: ",") + ")"
        case .or(let c): return "|(" + c.map(\.canon).sorted().joined(separator: ",") + ")"
        case .fact(let k, let m):
            switch m {
            case .equal(let v): return k + "=" + v.canon
            case .oneOf(let vs): return k + " in[" + vs.map(\.canon).joined(separator: ",") + "]"
            case .flags(let f): return k + " &" + String(f)
            }
        case .entitlements(let ops): return "ent[" + ops.map { String($0.code) + ":" + $0.arg.canon }.joined(separator: ",") + "]"
        }
    }

    /// as chaves usadas na árvore, para as regras de duplicata e de tipo de requisito
    func collectKeys(_ into: inout [String]) {
        switch self {
        case .and(let c), .or(let c): for n in c { n.collectKeys(&into) }
        case .fact(let k, _): into.append(k)
        case .entitlements: into.append(_LCRKeys.entitlements)
        }
    }
}

internal enum _LCRKeys {
    static let teamIdentifier = "team-identifier", signingIdentifier = "signing-identifier", cdhash = "cdhash",
               codeSigningFlags = "code-signing-flags", infoPlistHash = "info-plist-hash", isInitProcess = "is-init-proc",
               isMainBinary = "is-main-binary", isSIPProtected = "is-sip-protected", platform = "platform",
               validationCategory = "validation-category", teamMatchesCurrent = "team-identifier-for-current-process",
               entitlements = "entitlements"
    static let and = "$and", andArray = "$and-array", or = "$or", orArray = "$or-array", inOp = "$in",
               flagCheck = "$flag-check", query = "$query"

    static func kind(_ k: String) -> _LCRKind? {
        switch k {
        case teamIdentifier, signingIdentifier: return .string
        case cdhash, infoPlistHash: return .data
        case platform, validationCategory: return .int
        case isInitProcess, isMainBinary, isSIPProtected, teamMatchesCurrent: return .bool
        case codeSigningFlags: return .flags
        default: return nil
        }
    }
    /// chaves que cada tipo de requisito aceita (as restrições que a API Swift deixa pôr em cada um)
    static let process: Set<String> = [teamIdentifier, signingIdentifier, validationCategory, platform, isInitProcess,
                                       teamMatchesCurrent, cdhash, codeSigningFlags, isSIPProtected, infoPlistHash, entitlements]
    static let launch: Set<String> = process.subtracting([teamMatchesCurrent])
    static let onDisk: Set<String> = [cdhash, codeSigningFlags, entitlements, infoPlistHash, isMainBinary, isSIPProtected,
                                      platform, signingIdentifier, teamIdentifier, validationCategory]
}

// MARK: - Codable do nó

private struct _LCRAnyKey: CodingKey {
    var stringValue: String
    var intValue: Int? { nil }
    init(_ s: String) { stringValue = s }
    init?(stringValue: String) { self.stringValue = stringValue }
    init?(intValue: Int) { return nil }
}

private func _lcrEncodeScalar(_ v: _LCRScalar, _ c: inout KeyedEncodingContainer<_LCRAnyKey>, _ k: String) throws {
    switch v {
    case .string(let s): try c.encode(s, forKey: _LCRAnyKey(k))
    case .int(let i): try c.encode(i, forKey: _LCRAnyKey(k))
    case .bool(let b): try c.encode(b, forKey: _LCRAnyKey(k))
    case .data(let d): try c.encode(d, forKey: _LCRAnyKey(k))
    }
}

private func _lcrEncodeScalar(_ v: _LCRScalar, _ c: inout UnkeyedEncodingContainer) throws {
    switch v {
    case .string(let s): try c.encode(s)
    case .int(let i): try c.encode(i)
    case .bool(let b): try c.encode(b)
    case .data(let d): try c.encode(d)
    }
}

private func _lcrDecodeScalar(_ kind: _LCRKind, _ c: KeyedDecodingContainer<_LCRAnyKey>, _ k: String) throws -> _LCRScalar {
    let key = _LCRAnyKey(k)
    do {
        switch kind {
        case .string: return .string(try c.decode(String.self, forKey: key))
        case .int, .flags: return .int(try c.decode(Int64.self, forKey: key))
        case .bool: return .bool(try c.decode(Bool.self, forKey: key))
        case .data: return .data(try c.decode(Data.self, forKey: key))
        }
    } catch { throw ConstraintError.malformedConstraint }
}

private func _lcrDecodeScalar(_ kind: _LCRKind, _ c: inout UnkeyedDecodingContainer) throws -> _LCRScalar {
    do {
        switch kind {
        case .string: return .string(try c.decode(String.self))
        case .int, .flags: return .int(try c.decode(Int64.self))
        case .bool: return .bool(try c.decode(Bool.self))
        case .data: return .data(try c.decode(Data.self))
        }
    } catch { throw ConstraintError.malformedConstraint }
}

extension _LCRNode {
    func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _LCRAnyKey.self)
        switch self {
        case .and(let ch), .or(let ch):
            let isAnd: Bool = { if case .and = self { return true }; return false }()
            try c.encode(isAnd ? _LCRKeys.andArray : _LCRKeys.orArray, forKey: _LCRAnyKey("arrayKey"))
            try c.encode(isAnd ? _LCRKeys.and : _LCRKeys.or, forKey: _LCRAnyKey("key"))
            var a = c.nestedUnkeyedContainer(forKey: _LCRAnyKey("value"))
            for n in ch { try n.encode(to: a.superEncoder()) }
        case .fact(let k, let m):
            try c.encode(k, forKey: _LCRAnyKey("key"))
            switch m {
            case .equal(let v): try _lcrEncodeScalar(v, &c, "value")
            case .oneOf(let vs):
                var o = c.nestedContainer(keyedBy: _LCRAnyKey.self, forKey: _LCRAnyKey("value"))
                try o.encode(_LCRKeys.inOp, forKey: _LCRAnyKey("key"))
                var a = o.nestedUnkeyedContainer(forKey: _LCRAnyKey("valueArray"))
                for v in vs { try _lcrEncodeScalar(v, &a) }
            case .flags(let f):
                var o = c.nestedContainer(keyedBy: _LCRAnyKey.self, forKey: _LCRAnyKey("value"))
                try o.encode(_LCRKeys.flagCheck, forKey: _LCRAnyKey("key"))
                try o.encode(f, forKey: _LCRAnyKey("valueSingle"))
            }
        case .entitlements(let ops):
            try c.encode(_LCRKeys.entitlements, forKey: _LCRAnyKey("key"))
            try c.encode(_LCRKeys.query, forKey: _LCRAnyKey("operatorKey"))
            var a = c.nestedUnkeyedContainer(forKey: _LCRAnyKey("value"))
            for op in ops {
                var p = a.nestedUnkeyedContainer()
                try p.encode(op.code)
                try _lcrEncodeScalar(op.arg, &p)
            }
        }
    }

    /// decodifica um nó qualquer; erro de gramática = ConstraintError.malformedConstraint, como no macOS
    init(from decoder: any Decoder) throws {
        let c: KeyedDecodingContainer<_LCRAnyKey>
        let k: String
        do {
            c = try decoder.container(keyedBy: _LCRAnyKey.self)
            k = try c.decode(String.self, forKey: _LCRAnyKey("key"))
        } catch { throw ConstraintError.malformedConstraint }
        switch k {
        case _LCRKeys.and, _LCRKeys.or:
            var a: UnkeyedDecodingContainer
            do { a = try c.nestedUnkeyedContainer(forKey: _LCRAnyKey("value")) } catch { throw ConstraintError.malformedConstraint }
            var ch: [_LCRNode] = []
            while !a.isAtEnd {
                let sub: any Decoder
                do { sub = try a.superDecoder() } catch { throw ConstraintError.malformedConstraint }
                ch.append(try _LCRNode(from: sub))
            }
            self = k == _LCRKeys.and ? .and(ch) : .or(ch)
        case _LCRKeys.entitlements:
            var ops: [_LCRQueryOp] = []
            do {
                var a = try c.nestedUnkeyedContainer(forKey: _LCRAnyKey("value"))
                while !a.isAtEnd {
                    var p = try a.nestedUnkeyedContainer()
                    let code = try p.decode(Int64.self)
                    let arg: _LCRScalar
                    if let s = try? p.decode(String.self) { arg = .string(s) }
                    else if let b = try? p.decode(Bool.self) { arg = .bool(b) }
                    else { arg = .int(try p.decode(Int64.self)) }
                    ops.append(_LCRQueryOp(code: code, arg: arg))
                }
            } catch { throw ConstraintError.malformedConstraint }
            self = .entitlements(ops)
        default:
            guard let kind = _LCRKeys.kind(k) else { throw ConstraintError.malformedConstraint }
            if let o = try? c.nestedContainer(keyedBy: _LCRAnyKey.self, forKey: _LCRAnyKey("value")) {
                let op: String
                do { op = try o.decode(String.self, forKey: _LCRAnyKey("key")) } catch { throw ConstraintError.malformedConstraint }
                if op == _LCRKeys.inOp, kind != .flags {
                    var a: UnkeyedDecodingContainer
                    do { a = try o.nestedUnkeyedContainer(forKey: _LCRAnyKey("valueArray")) } catch { throw ConstraintError.malformedConstraint }
                    var vs: [_LCRScalar] = []
                    while !a.isAtEnd { vs.append(try _lcrDecodeScalar(kind, &a)) }
                    self = .fact(k, .oneOf(vs))
                } else if op == _LCRKeys.flagCheck, kind == .flags {
                    guard case .int(let f) = try _lcrDecodeScalar(.flags, o, "valueSingle") else { throw ConstraintError.malformedConstraint }
                    self = .fact(k, .flags(f))
                } else { throw ConstraintError.malformedConstraint }
            } else {
                guard kind != .flags else { throw ConstraintError.malformedConstraint }
                self = .fact(k, .equal(try _lcrDecodeScalar(kind, c, "value")))
            }
        }
    }
}

/// o nó por trás de uma restrição: as do framework o têm direto; uma restrição de fora passa pela codificação dela
internal protocol _LCRNodeConvertible { var _lcrNode: _LCRNode { get } }

private struct _LCRNodeBox: Codable {
    let node: _LCRNode
    init(_ n: _LCRNode) { node = n }
    init(from decoder: any Decoder) throws { node = try _LCRNode(from: decoder) }
    func encode(to encoder: any Encoder) throws { try node.encode(to: encoder) }
}

internal func _lcrNode(of c: any Encodable) throws -> _LCRNode {
    if let n = c as? _LCRNodeConvertible { return n._lcrNode }
    do {
        let d = try JSONEncoder().encode(_LCREncodableBox(c))
        return try JSONDecoder().decode(_LCRNodeBox.self, from: d).node
    } catch { throw ConstraintError.malformedConstraint }
}

private struct _LCREncodableBox: Encodable {
    let v: any Encodable
    init(_ v: any Encodable) { self.v = v }
    func encode(to encoder: any Encoder) throws { try v.encode(to: encoder) }
}

/// decodifica uma restrição concreta: o nó tem de ser um fato da chave dela
private func _lcrDecodeFact(_ decoder: any Decoder, key: String) throws -> _LCRMatch {
    guard case .fact(let k, let m) = try _LCRNode(from: decoder), k == key else { throw ConstraintError.malformedConstraint }
    return m
}

// MARK: - requisitos

/// valida uma árvore para um tipo de requisito: topo é $and/$or, chaves aceitas pelo tipo e sem repetição
internal func _lcrCheck(_ n: _LCRNode, allowed: Set<String>, unsupported: ConstraintError) throws {
    var keys: [String] = []
    n.collectKeys(&keys)
    var seen = Set<String>()
    for k in keys {
        guard allowed.contains(k) else { throw unsupported }
        if k == _LCRKeys.entitlements { continue }
        guard seen.insert(k).inserted else { throw ConstraintError.duplicateKey }
    }
}

private func _lcrTop(_ decoder: any Decoder) throws -> (KeyedDecodingContainer<_LCRAnyKey>, _LCRNode) {
    let c: KeyedDecodingContainer<_LCRAnyKey>
    let sub: any Decoder
    do {
        c = try decoder.container(keyedBy: _LCRAnyKey.self)
        sub = try c.superDecoder(forKey: _LCRAnyKey("value"))
    } catch { throw ConstraintError.malformedConstraint }
    let n = try _LCRNode(from: sub)
    switch n { case .and, .or: return (c, n); default: throw ConstraintError.malformedConstraint }
}

public struct ProcessCodeRequirement: Sendable, Codable {
    internal let node: _LCRNode
    internal init(checked n: _LCRNode, unsupported: ConstraintError = .unsupportedConstraintForRequirementType) throws {
        try _lcrCheck(n, allowed: _LCRKeys.process, unsupported: unsupported)
        node = n
    }

    public static func allOf(@ProcessConstraintBuilder requirement: () -> [any ProcessConstraint]) throws -> ProcessCodeRequirement {
        try ProcessCodeRequirement(checked: .and(try requirement().map { try _lcrNode(of: $0) }))
    }
    public static func anyOf(@ProcessConstraintBuilder requirement: () -> [any ProcessConstraint]) throws -> ProcessCodeRequirement {
        try ProcessCodeRequirement(checked: .or(try requirement().map { try _lcrNode(of: $0) }))
    }
    public init(_ launchRequirement: LaunchCodeRequirement) throws { try self.init(checked: launchRequirement.node) }
    public init(_ onDiskRequirement: OnDiskCodeRequirement) throws { try self.init(checked: onDiskRequirement.node) }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _LCRAnyKey.self)
        try node.encode(to: c.superEncoder(forKey: _LCRAnyKey("value")))
    }
    public init(from decoder: any Decoder) throws {
        try self.init(checked: try _lcrTop(decoder).1, unsupported: .malformedConstraint)
    }
}

extension ProcessCodeRequirement: Equatable {
    public static func == (lhs: ProcessCodeRequirement, rhs: ProcessCodeRequirement) -> Bool { lhs.node.canon == rhs.node.canon }
}

public struct LaunchCodeRequirement: Sendable, Codable {
    internal let node: _LCRNode
    internal init(checked n: _LCRNode, unsupported: ConstraintError = .unsupportedConstraintForRequirementType) throws {
        try _lcrCheck(n, allowed: _LCRKeys.launch, unsupported: unsupported)
        node = n
    }

    public static func allOf(@LaunchConstraintBuilder requirement: () -> [any LaunchConstraint]) throws -> LaunchCodeRequirement {
        try LaunchCodeRequirement(checked: .and(try requirement().map { try _lcrNode(of: $0) }))
    }
    public static func anyOf(@LaunchConstraintBuilder requirement: () -> [any LaunchConstraint]) throws -> LaunchCodeRequirement {
        try LaunchCodeRequirement(checked: .or(try requirement().map { try _lcrNode(of: $0) }))
    }
    public init(_ processRequirement: ProcessCodeRequirement) throws { try self.init(checked: processRequirement.node) }
    public init(_ onDiskRequirement: OnDiskCodeRequirement) throws { try self.init(checked: onDiskRequirement.node) }

    /// a categoria de restrição de lançamento: o macOS 27 só aceita 0 (medido)
    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _LCRAnyKey.self)
        try c.encode(Int64(0), forKey: _LCRAnyKey("constraintCategory"))
        try node.encode(to: c.superEncoder(forKey: _LCRAnyKey("value")))
    }
    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _LCRAnyKey.self)
        let cat = try c.decode(Int64.self, forKey: _LCRAnyKey("constraintCategory"))
        guard cat == 0 else {
            throw DecodingError.dataCorruptedError(forKey: _LCRAnyKey("constraintCategory"), in: c,
                                                   debugDescription: "Cannot initialize ConstraintCategory from invalid Int64 value \(cat)")
        }
        try self.init(checked: try _lcrTop(decoder).1, unsupported: .malformedConstraint)
    }
}

extension LaunchCodeRequirement: Equatable {
    public static func == (lhs: LaunchCodeRequirement, rhs: LaunchCodeRequirement) -> Bool { lhs.node.canon == rhs.node.canon }
}

public struct OnDiskCodeRequirement: Sendable, Codable {
    internal let node: _LCRNode
    internal init(checked n: _LCRNode, unsupported: ConstraintError = .unsupportedConstraintForRequirementType) throws {
        try _lcrCheck(n, allowed: _LCRKeys.onDisk, unsupported: unsupported)
        node = n
    }

    public static func allOf(@OnDiskConstraintBuilder requirement: () -> [any OnDiskConstraint]) throws -> OnDiskCodeRequirement {
        try OnDiskCodeRequirement(checked: .and(try requirement().map { try _lcrNode(of: $0) }))
    }
    public static func anyOf(@OnDiskConstraintBuilder requirement: () -> [any OnDiskConstraint]) throws -> OnDiskCodeRequirement {
        try OnDiskCodeRequirement(checked: .or(try requirement().map { try _lcrNode(of: $0) }))
    }
    public init(_ processRequirement: ProcessCodeRequirement) throws { try self.init(checked: processRequirement.node) }
    public init(_ launchRequirement: LaunchCodeRequirement) throws { try self.init(checked: launchRequirement.node) }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _LCRAnyKey.self)
        try node.encode(to: c.superEncoder(forKey: _LCRAnyKey("value")))
    }
    public init(from decoder: any Decoder) throws {
        try self.init(checked: try _lcrTop(decoder).1, unsupported: .malformedConstraint)
    }
}

extension OnDiskCodeRequirement: Equatable {
    public static func == (lhs: OnDiskCodeRequirement, rhs: OnDiskCodeRequirement) -> Bool { lhs.node.canon == rhs.node.canon }
}

// MARK: - protocolos e construtores

public protocol ProcessConstraint: Decodable, Encodable, Sendable {}
public protocol LaunchConstraint: Decodable, Encodable, Sendable {}
public protocol OnDiskConstraint: Decodable, Encodable, Sendable {}

@resultBuilder
public struct ProcessConstraintBuilder {
    public static func buildBlock(_ components: [any ProcessConstraint]...) -> [any ProcessConstraint] { components.flatMap { $0 } }
    public static func buildExpression(_ expression: any ProcessConstraint) -> [any ProcessConstraint] { [expression] }
    public static func buildExpression(_ expression: [any ProcessConstraint]) -> [any ProcessConstraint] { expression }
    public static func buildOptional(_ component: [any ProcessConstraint]?) -> [any ProcessConstraint] { component ?? [] }
    public static func buildEither(first component: [any ProcessConstraint]) -> [any ProcessConstraint] { component }
    public static func buildEither(second component: [any ProcessConstraint]) -> [any ProcessConstraint] { component }
}

@resultBuilder
public struct LaunchConstraintBuilder {
    public static func buildBlock(_ components: [any LaunchConstraint]...) -> [any LaunchConstraint] { components.flatMap { $0 } }
    public static func buildExpression(_ expression: any LaunchConstraint) -> [any LaunchConstraint] { [expression] }
    public static func buildExpression(_ expression: [any LaunchConstraint]) -> [any LaunchConstraint] { expression }
    public static func buildOptional(_ component: [any LaunchConstraint]?) -> [any LaunchConstraint] { component ?? [] }
    public static func buildEither(first component: [any LaunchConstraint]) -> [any LaunchConstraint] { component }
    public static func buildEither(second component: [any LaunchConstraint]) -> [any LaunchConstraint] { component }
}

@resultBuilder
public struct OnDiskConstraintBuilder {
    public static func buildBlock(_ components: [any OnDiskConstraint]...) -> [any OnDiskConstraint] { components.flatMap { $0 } }
    public static func buildExpression(_ expression: any OnDiskConstraint) -> [any OnDiskConstraint] { [expression] }
    public static func buildExpression(_ expression: [any OnDiskConstraint]) -> [any OnDiskConstraint] { expression }
    public static func buildOptional(_ component: [any OnDiskConstraint]?) -> [any OnDiskConstraint] { component ?? [] }
    public static func buildEither(first component: [any OnDiskConstraint]) -> [any OnDiskConstraint] { component }
    public static func buildEither(second component: [any OnDiskConstraint]) -> [any OnDiskConstraint] { component }
}

/// a conjunção/disjunção aninhada que allOf/anyOf soltos devolvem (no macOS: ProcessConstraintConjunction etc.)
internal struct _LCRGroup: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    let _lcrNode: _LCRNode
    init(_ n: _LCRNode) { _lcrNode = n }
    init(from decoder: any Decoder) throws {
        let n = try _LCRNode(from: decoder)
        switch n { case .and, .or: _lcrNode = n; default: throw ConstraintError.malformedConstraint }
    }
    func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
}

/// o nó de cada restrição do bloco; uma restrição que não codifica vira nó vazio que nunca é satisfeito
private func _lcrNodes(_ cs: [any Encodable]) -> [_LCRNode] { cs.map { (try? _lcrNode(of: $0)) ?? .or([]) } }

public func allOf(@ProcessConstraintBuilder requirement: () -> [any ProcessConstraint]) -> any ProcessConstraint { _LCRGroup(.and(_lcrNodes(requirement()))) }
public func allOf(@LaunchConstraintBuilder requirement: () -> [any LaunchConstraint]) -> any LaunchConstraint { _LCRGroup(.and(_lcrNodes(requirement()))) }
public func allOf(@OnDiskConstraintBuilder requirement: () -> [any OnDiskConstraint]) -> any OnDiskConstraint { _LCRGroup(.and(_lcrNodes(requirement()))) }
public func anyOf(@ProcessConstraintBuilder requirement: () -> [any ProcessConstraint]) -> any ProcessConstraint { _LCRGroup(.or(_lcrNodes(requirement()))) }
public func anyOf(@LaunchConstraintBuilder requirement: () -> [any LaunchConstraint]) -> any LaunchConstraint { _LCRGroup(.or(_lcrNodes(requirement()))) }
public func anyOf(@OnDiskConstraintBuilder requirement: () -> [any OnDiskConstraint]) -> any OnDiskConstraint { _LCRGroup(.or(_lcrNodes(requirement()))) }

// MARK: - restrições de valor

public struct CodeDirectoryHash: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    public typealias OutType = CodeDirectoryHash
    public typealias DataType = Data
    internal let m: _LCRMatch
    internal init(m: _LCRMatch) { self.m = m }
    var _lcrNode: _LCRNode { .fact(_LCRKeys.cdhash, m) }

    public init(_ value: Data) { m = .equal(.data(value)) }
    public static func `in`(_ value: CodeDirectoryHash.DataType...) -> CodeDirectoryHash.OutType { CodeDirectoryHash(m: .oneOf(value.map { .data($0) })) }
    public static func `in`(_ values: [CodeDirectoryHash.DataType]) -> CodeDirectoryHash.OutType { CodeDirectoryHash(m: .oneOf(values.map { .data($0) })) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws { m = try _lcrDecodeFact(decoder, key: _LCRKeys.cdhash) }
}

public struct InfoPlistHash: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    public typealias OutType = InfoPlistHash
    public typealias DataType = Data
    internal let m: _LCRMatch
    internal init(m: _LCRMatch) { self.m = m }
    var _lcrNode: _LCRNode { .fact(_LCRKeys.infoPlistHash, m) }

    public init(_ value: Data) { m = .equal(.data(value)) }
    public static func `in`(_ value: InfoPlistHash.DataType...) -> InfoPlistHash.OutType { InfoPlistHash(m: .oneOf(value.map { .data($0) })) }
    public static func `in`(_ values: [InfoPlistHash.DataType]) -> InfoPlistHash.OutType { InfoPlistHash(m: .oneOf(values.map { .data($0) })) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws { m = try _lcrDecodeFact(decoder, key: _LCRKeys.infoPlistHash) }
}

public struct SigningIdentifier: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    public typealias OutType = SigningIdentifier
    public typealias DataType = String
    internal let m: _LCRMatch
    internal init(m: _LCRMatch) { self.m = m }
    var _lcrNode: _LCRNode { .fact(_LCRKeys.signingIdentifier, m) }

    public init(_ value: String) { m = .equal(.string(value)) }
    public static func `in`(_ value: SigningIdentifier.DataType...) -> SigningIdentifier.OutType { SigningIdentifier(m: .oneOf(value.map { .string($0) })) }
    public static func `in`(_ values: [SigningIdentifier.DataType]) -> SigningIdentifier.OutType { SigningIdentifier(m: .oneOf(values.map { .string($0) })) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws { m = try _lcrDecodeFact(decoder, key: _LCRKeys.signingIdentifier) }
}

public struct TeamIdentifier: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    public typealias OutType = TeamIdentifier
    public typealias DataType = String
    internal let m: _LCRMatch
    internal init(m: _LCRMatch) { self.m = m }
    var _lcrNode: _LCRNode { .fact(_LCRKeys.teamIdentifier, m) }

    public init(_ value: String) { m = .equal(.string(value)) }
    public static func `in`(_ value: TeamIdentifier.DataType...) -> TeamIdentifier.OutType { TeamIdentifier(m: .oneOf(value.map { .string($0) })) }
    public static func `in`(_ values: [TeamIdentifier.DataType]) -> TeamIdentifier.OutType { TeamIdentifier(m: .oneOf(values.map { .string($0) })) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws { m = try _lcrDecodeFact(decoder, key: _LCRKeys.teamIdentifier) }
}

public struct PlatformType: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    public typealias OutType = PlatformType
    public typealias DataType = PlatformType.Value
    /// a plataforma do binário (LC_BUILD_VERSION); 1...12 são as do macOS 27 (5 é a bridgeOS, sem nome público)
    public struct Value {
        public let rawValue: Int64
        internal init(_r: Int64) { rawValue = _r }
        public init?(rawValue: Int64) {
            guard (1...12).contains(rawValue) else { return nil }
            self.rawValue = rawValue
        }
        public static let macOS = Value(_r: 1)
        public static let iOS = Value(_r: 2)
        public static let tvOS = Value(_r: 3)
        public static let watchOS = Value(_r: 4)
        public static let macCatalyst = Value(_r: 6)
        public static let iOSSimulator = Value(_r: 7)
        public static let tvOSSimulator = Value(_r: 8)
        public static let watchOSSimulator = Value(_r: 9)
        public static let driverKit = Value(_r: 10)
        public static let visionOS = Value(_r: 11)
        public static let visionOSSimulator = Value(_r: 12)
        public typealias RawValue = Int64
    }
    internal let m: _LCRMatch
    internal init(m: _LCRMatch) { self.m = m }
    var _lcrNode: _LCRNode { .fact(_LCRKeys.platform, m) }

    public init(_ value: PlatformType.Value) { m = .equal(.int(value.rawValue)) }
    public static func `in`(_ value: PlatformType.DataType...) -> PlatformType.OutType { PlatformType(m: .oneOf(value.map { .int($0.rawValue) })) }
    public static func `in`(_ values: [PlatformType.DataType]) -> PlatformType.OutType { PlatformType(m: .oneOf(values.map { .int($0.rawValue) })) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws { m = try _lcrDecodeFact(decoder, key: _LCRKeys.platform) }
}

public struct ValidationCategory: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    public typealias OutType = ValidationCategory
    public typealias DataType = ValidationCategory.Value
    /// a categoria de validação da assinatura (0...10 no macOS 27; 7, 8 e 9 sem nome público)
    public struct Value {
        public let rawValue: Int64
        internal init(_r: Int64) { rawValue = _r }
        public init?(rawValue: Int64) {
            guard (0...10).contains(rawValue) else { return nil }
            self.rawValue = rawValue
        }
        public static let platform = Value(_r: 1)
        public static let testflight = Value(_r: 2)
        public static let development = Value(_r: 3)
        public static let appStore = Value(_r: 4)
        public static let enterprise = Value(_r: 5)
        public static let developerID = Value(_r: 6)
        public static let none = Value(_r: 10)
        public typealias RawValue = Int64
    }
    internal let m: _LCRMatch
    internal init(m: _LCRMatch) { self.m = m }
    var _lcrNode: _LCRNode { .fact(_LCRKeys.validationCategory, m) }

    public init(_ value: ValidationCategory.Value) { m = .equal(.int(value.rawValue)) }
    public static func `in`(_ value: ValidationCategory.DataType...) -> ValidationCategory.OutType { ValidationCategory(m: .oneOf(value.map { .int($0.rawValue) })) }
    public static func `in`(_ values: [ValidationCategory.DataType]) -> ValidationCategory.OutType { ValidationCategory(m: .oneOf(values.map { .int($0.rawValue) })) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws { m = try _lcrDecodeFact(decoder, key: _LCRKeys.validationCategory) }
}

// MARK: - flags de assinatura (os bits CS_* do kernel e do CodeDirectory)

public struct ProcessCodeSigningFlags: ProcessConstraint, LaunchConstraint, _LCRNodeConvertible {
    public typealias OutType = ProcessCodeSigningFlags
    public typealias DataType = ProcessCodeSigningFlags.ValueSet
    public struct ValueSet {
        public let rawValue: Int64
        public init(rawValue: Int64) { self.rawValue = rawValue }
        public static let isDynamicallyValid = ValueSet(rawValue: 0x1)                     // CS_VALID
        public static let isAdhocSigned = ValueSet(rawValue: 0x2)                          // CS_ADHOC
        public static let isDebuggable = ValueSet(rawValue: 0x4)                           // CS_GET_TASK_ALLOW
        public static let signalsBusErrorOnCodeSigningFailure = ValueSet(rawValue: 0x100)  // CS_HARD
        public static let terminatesOnCodeSigningFailure = ValueSet(rawValue: 0x200)       // CS_KILL
        public static let isCertificateExpirationEnforced = ValueSet(rawValue: 0x400)      // CS_CHECK_EXPIRATION
        public static let isDynamicLinkerPolicyHardened = ValueSet(rawValue: 0x800)        // CS_RESTRICT
        public static let isCodeSignatureRequiredForAllExecutableCode = ValueSet(rawValue: 0x1000) // CS_ENFORCEMENT
        public static let isLibraryValidationRequired = ValueSet(rawValue: 0x2000)         // CS_REQUIRE_LV
        public static let isHardenedRuntimeEnforced = ValueSet(rawValue: 0x10000)          // CS_RUNTIME
        public static let isSignedByLinker = ValueSet(rawValue: 0x20000)                   // CS_LINKER_SIGNED
        public static let isPlatformSigned = ValueSet(rawValue: 0x4000000)                 // CS_PLATFORM_BINARY
        public static let isDebugged = ValueSet(rawValue: 0x10000000)                      // CS_DEBUGGED
        public static let isSigned = ValueSet(rawValue: 0x20000000)                        // CS_SIGNED
        public typealias ArrayLiteralElement = ProcessCodeSigningFlags.ValueSet
        public typealias Element = ProcessCodeSigningFlags.ValueSet
        public typealias RawValue = Int64
    }
    internal let f: Int64
    var _lcrNode: _LCRNode { .fact(_LCRKeys.codeSigningFlags, .flags(f)) }
    internal init(f: Int64) { self.f = f }

    /// as flags do processo têm de conter todas as dadas (medido: (flags & dadas) == dadas)
    public static func isSuperset(of: ProcessCodeSigningFlags.DataType) -> ProcessCodeSigningFlags.OutType { ProcessCodeSigningFlags(f: of.rawValue) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws {
        guard case .flags(let v) = try _lcrDecodeFact(decoder, key: _LCRKeys.codeSigningFlags) else { throw ConstraintError.malformedConstraint }
        f = v
    }
}

public struct OnDiskCodeSigningFlags: OnDiskConstraint, _LCRNodeConvertible {
    public typealias OutType = OnDiskCodeSigningFlags
    public typealias DataType = OnDiskCodeSigningFlags.ValueSet
    public struct ValueSet {
        public let rawValue: Int64
        public init(rawValue: Int64) { self.rawValue = rawValue }
        public static let isAdhocSigned = ValueSet(rawValue: 0x2)
        public static let signalsBusErrorOnCodeSigningFailure = ValueSet(rawValue: 0x100)
        public static let terminatesOnCodeSigningFailure = ValueSet(rawValue: 0x200)
        public static let isCertificateExpirationEnforced = ValueSet(rawValue: 0x400)
        public static let isDynamicLinkerPolicyHardened = ValueSet(rawValue: 0x800)
        public static let isCodeSignatureRequiredForAllExecutableCode = ValueSet(rawValue: 0x1000)
        public static let isLibraryValidationRequired = ValueSet(rawValue: 0x2000)
        public static let isHardenedRuntimeEnforced = ValueSet(rawValue: 0x10000)
        public static let isSignedByLinker = ValueSet(rawValue: 0x20000)
        public typealias ArrayLiteralElement = OnDiskCodeSigningFlags.ValueSet
        public typealias Element = OnDiskCodeSigningFlags.ValueSet
        public typealias RawValue = Int64
    }
    internal let f: Int64
    var _lcrNode: _LCRNode { .fact(_LCRKeys.codeSigningFlags, .flags(f)) }
    internal init(f: Int64) { self.f = f }

    /// as flags do CodeDirectory têm de conter todas as dadas
    public static func isSuperset(of: OnDiskCodeSigningFlags.DataType) -> OnDiskCodeSigningFlags.OutType { OnDiskCodeSigningFlags(f: of.rawValue) }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws {
        guard case .flags(let v) = try _lcrDecodeFact(decoder, key: _LCRKeys.codeSigningFlags) else { throw ConstraintError.malformedConstraint }
        f = v
    }
}

// MARK: - restrições booleanas

public struct IsInitProcess: ProcessConstraint, LaunchConstraint, _LCRNodeConvertible {
    internal let v: Bool
    var _lcrNode: _LCRNode { .fact(_LCRKeys.isInitProcess, .equal(.bool(v))) }
    public init() { v = true }
    public init(_ value: Bool) { v = value }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws {
        guard case .equal(.bool(let b)) = try _lcrDecodeFact(decoder, key: _LCRKeys.isInitProcess) else { throw ConstraintError.malformedConstraint }
        v = b
    }
}

public struct IsMainBinary: OnDiskConstraint, _LCRNodeConvertible {
    internal let v: Bool
    var _lcrNode: _LCRNode { .fact(_LCRKeys.isMainBinary, .equal(.bool(v))) }
    public init() { v = true }
    public init(_ value: Bool) { v = value }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws {
        guard case .equal(.bool(let b)) = try _lcrDecodeFact(decoder, key: _LCRKeys.isMainBinary) else { throw ConstraintError.malformedConstraint }
        v = b
    }
}

public struct IsSIPProtected: ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    internal let v: Bool
    var _lcrNode: _LCRNode { .fact(_LCRKeys.isSIPProtected, .equal(.bool(v))) }
    public init() { v = true }
    public init(_ value: Bool) { v = value }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws {
        guard case .equal(.bool(let b)) = try _lcrDecodeFact(decoder, key: _LCRKeys.isSIPProtected) else { throw ConstraintError.malformedConstraint }
        v = b
    }
}

public struct TeamIdentifierMatchesCurrentProcess: ProcessConstraint, _LCRNodeConvertible {
    internal let v: Bool
    var _lcrNode: _LCRNode { .fact(_LCRKeys.teamMatchesCurrent, .equal(.bool(v))) }
    public init() { v = true }
    public init(_ value: Bool) { v = value }
    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    public init(from decoder: any Decoder) throws {
        guard case .equal(.bool(let b)) = try _lcrDecodeFact(decoder, key: _LCRKeys.teamMatchesCurrent) else { throw ConstraintError.malformedConstraint }
        v = b
    }
}

// MARK: - consulta de entitlements

/// a consulta muda o próprio objeto e o devolve (medido: q.key("b") === q); como no macOS, é @unchecked Sendable:
/// montar a mesma consulta em duas threads ao mesmo tempo não é seguro
@available(macOS 14.4, iOS 17.4, tvOS 17.4, watchOS 10.4, visionOS 1.1, *)
public class EntitlementsQuery: @unchecked Sendable, ProcessConstraint, LaunchConstraint, OnDiskConstraint, _LCRNodeConvertible {
    public enum DataType: Int64 {
        public typealias RawValue = Int64
        case dictionary = 1
        case array = 2
        case integer = 3
        case string = 4
        case boolean = 5
    }

    private var ops: [_LCRQueryOp]
    internal init(ops: [_LCRQueryOp]) { self.ops = ops }
    var _lcrNode: _LCRNode { .entitlements(ops) }

    private func push(_ code: Int64, _ arg: _LCRScalar) -> EntitlementsQuery {
        ops.append(_LCRQueryOp(code: code, arg: arg))
        return self
    }

    public static func key(_ keyName: String) -> EntitlementsQuery { EntitlementsQuery(ops: [_LCRQueryOp(code: _LCRQueryOp.key, arg: .string(keyName))]) }
    public func key(_ keyName: String) -> EntitlementsQuery { push(_LCRQueryOp.key, .string(keyName)) }
    public func elementAtIndex(_ index: Int64) -> EntitlementsQuery { push(_LCRQueryOp.elementAtIndex, .int(index)) }
    public func matchSingle(_ value: String) -> EntitlementsQuery { push(_LCRQueryOp.matchSingleString, .string(value)) }
    public func matchPrefixSingle(_ value: String) -> EntitlementsQuery { push(_LCRQueryOp.matchPrefixSingle, .string(value)) }
    public func match(_ value: Bool) -> EntitlementsQuery { push(_LCRQueryOp.matchBool, .bool(value)) }
    public func match(_ value: String) -> EntitlementsQuery { push(_LCRQueryOp.matchString, .string(value)) }
    public func matchSingle(_ value: Int64) -> EntitlementsQuery { push(_LCRQueryOp.matchSingleInt, .int(value)) }
    public func matchPrefix(_ value: String) -> EntitlementsQuery { push(_LCRQueryOp.matchPrefix, .string(value)) }
    public static func keyPrefix(_ keyPrefix: String) -> EntitlementsQuery { EntitlementsQuery(ops: [_LCRQueryOp(code: _LCRQueryOp.keyPrefix, arg: .string(keyPrefix))]) }
    public func keyPrefix(_ keyPrefix: String) -> EntitlementsQuery { push(_LCRQueryOp.keyPrefix, .string(keyPrefix)) }
    public func match(_ value: Int64) -> EntitlementsQuery { push(_LCRQueryOp.matchInt, .int(value)) }
    public func matchType(_ value: EntitlementsQuery.DataType) -> EntitlementsQuery { push(_LCRQueryOp.matchType, .int(value.rawValue)) }

    public func encode(to encoder: any Encoder) throws { try _lcrNode.encode(to: encoder) }
    required public init(from decoder: any Decoder) throws {
        guard case .entitlements(let o) = try _LCRNode(from: decoder) else { throw ConstraintError.malformedConstraint }
        ops = o
    }
}

// MARK: - erros

public enum ConstraintError: Error {
    case duplicateKey
    case malformedConstraint
    case unsupportedConstraintForRequirementType
    case taskIsNoLongerValid
}

// MARK: - conformidades dos valores

extension ProcessCodeSigningFlags.ValueSet: OptionSet {}
extension ProcessCodeSigningFlags.ValueSet: Encodable {}
extension ProcessCodeSigningFlags.ValueSet: Decodable {}
extension ProcessCodeSigningFlags.ValueSet: Sendable {}
extension OnDiskCodeSigningFlags.ValueSet: OptionSet {}
extension OnDiskCodeSigningFlags.ValueSet: Encodable {}
extension OnDiskCodeSigningFlags.ValueSet: Decodable {}
extension OnDiskCodeSigningFlags.ValueSet: Sendable {}
extension EntitlementsQuery.DataType: Equatable {}
extension EntitlementsQuery.DataType: Hashable {}
extension EntitlementsQuery.DataType: RawRepresentable {}
extension PlatformType.Value: RawRepresentable {}
extension PlatformType.Value: Hashable {}
extension PlatformType.Value: Encodable {}
extension PlatformType.Value: Decodable {}
extension PlatformType.Value: Sendable {}
extension ValidationCategory.Value: RawRepresentable {}
extension ValidationCategory.Value: Hashable {}
extension ValidationCategory.Value: Encodable {}
extension ValidationCategory.Value: Decodable {}
extension ValidationCategory.Value: Sendable {}
extension ConstraintError: Equatable {}
extension ConstraintError: Hashable {}
