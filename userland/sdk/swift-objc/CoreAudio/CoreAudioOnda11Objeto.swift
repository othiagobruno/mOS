// mOS — onda 11: a base das classes AudioHardware* do overlay Swift do CoreAudio (macOS 15+): AudioHardwareObject,
// AudioHardwareError, AudioHardwareDirection, PropertyAddress e PropertyListenerDelegate, com as assinaturas do
// .swiftinterface da Apple para os nomes mangled saírem iguais. Cada propriedade é uma chamada ao HAL do libSystem
// (AudioObjectGetPropertyData/SetPropertyData..., userland/libsystem/coreaudio.c); o erro do HAL vira
// AudioHardwareError, como no macOS. Medido no macOS 27.2 (14 dez. 2026): um id que não existe faz name lançar
// AudioHardwareError('!obj') e hasProperty devolver false; owner e ownedObjects devolvem AudioHardwareObject da classe
// base; o errorDescription de um código que o HAL não conhece é "".
import Foundation
import Dispatch
import Darwin

@available(macOS 15.0, *)
public func PropertyAddress(_ selector: AudioObjectPropertySelector,
                            scope: AudioObjectPropertyScope = AudioObjectPropertyScope(kAudioObjectPropertyScopeGlobal),
                            element: AudioObjectPropertyElement = AudioObjectPropertyElement(kAudioObjectPropertyElementMain))
    -> AudioObjectPropertyAddress {
    AudioObjectPropertyAddress(mSelector: selector, mScope: scope, mElement: element)
}

@available(macOS 15.0, *)
public protocol PropertyListenerDelegate {
    func propertiesChanged(properties: [AudioObjectPropertyAddress])
}

@available(macOS 15.0, *)
public struct AudioHardwareError: LocalizedError, Sendable {
    public let error: Int32

    public init(_ err: Int32) { error = err }

    /// texto do código do HAL (AudioHardwareBase.h); "" para um código que não é do HAL, como no macOS
    public var errorDescription: String? {
        switch UInt32(bitPattern: error) {
        case 0: return "A chamada terminou sem erro."
        case _ca.eUnknownProperty: return "O objeto de áudio não conhece a propriedade nesse endereço."
        case _ca.eBadObject: return "O AudioObjectID não corresponde a um objeto de áudio válido."
        case _ca.eBadPropertySize: return "O buffer da propriedade tem o tamanho errado."
        case _ca.eIllegalOperation: return "A operação pedida não pôde ser concluída."
        case _ca.eUnsupported: return "O objeto de áudio não suporta a operação pedida."
        case _ca.eNotRunning: return "A chamada precisa do hardware em funcionamento, e ele está parado."
        case _ca.eUnspecified: return "A chamada falhou sem dar uma mensagem de erro."
        case _ca.eBadDevice: return "O AudioObjectID não corresponde a um dispositivo de áudio válido."
        case _ca.eBadStream: return "O AudioObjectID não corresponde a um stream de áudio válido."
        case _ca.ePermissions: return "O processo não tem permissão para a operação pedida."
        case _ca.eUnsupportedFormat: return "O stream de áudio não suporta o formato pedido."
        case _ca.eNotReady: return "O objeto de áudio não está pronto para a operação pedida."
        default: return ""
        }
    }
}

@available(macOS 15.0, *)
public enum AudioHardwareDirection: UInt32, Sendable {
    case output = 0
    case input = 1
}

@available(macOS 15.0, *)
extension AudioObjectPropertyAddress: Hashable {
    public static func == (lhs: AudioObjectPropertyAddress, rhs: AudioObjectPropertyAddress) -> Bool {
        lhs.mSelector == rhs.mSelector && lhs.mScope == rhs.mScope && lhs.mElement == rhs.mElement
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(mSelector)
        hasher.combine(mScope)
        hasher.combine(mElement)
    }
}

// ---------------------------------------------------------------- constantes do HAL (AudioHardware*.h)

internal enum _ca {
    @inline(__always) static func fcc(_ s: StaticString) -> UInt32 {
        s.withUTF8Buffer { b in b.reduce(0) { $0 << 8 | UInt32($1) } }
    }
    static let system: AudioObjectID = 1
    static let unknown: AudioObjectID = 0
    static let global = fcc("glob"), input = fcc("inpt"), output = fcc("outp")
    // erros
    static let eUnknownProperty = fcc("who?"), eBadObject = fcc("!obj"), eBadPropertySize = fcc("!siz")
    static let eIllegalOperation = fcc("nope"), eUnsupported = fcc("unop"), eNotRunning = fcc("stop")
    static let eUnspecified = fcc("what"), eBadDevice = fcc("!dev"), eBadStream = fcc("!str")
    static let ePermissions = fcc("!hog"), eUnsupportedFormat = fcc("!dat"), eNotReady = fcc("nrdy")
    // classes
    static let cAggregate = fcc("aagg"), cDevice = fcc("adev"), cClock = fcc("aclk")
}

/// trava simples sobre pthread_mutex (o Foundation do mOS não tem NSLock)
internal final class _CATrava {
    private let m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
    init() { pthread_mutex_init(m, nil) }
    deinit { pthread_mutex_destroy(m); m.deallocate() }
    func lock() { pthread_mutex_lock(m) }
    func unlock() { pthread_mutex_unlock(m) }
}

@inline(__always) internal func _caSw(_ s: NSString) -> String { String._unconditionallyBridgeFromObjectiveC(s) }

@inline(__always) internal func _caCheck(_ rc: Int32) throws {
    if rc != 0 { throw AudioHardwareError(rc) }
}

// ---------------------------------------------------------------- AudioHardwareObject

@available(macOS 15.0, *)
open class AudioHardwareObject: @unchecked Sendable {
    final public let id: AudioObjectID

    private let _trava = _CATrava()
    private var _delegados: [any PropertyListenerDelegate] = []
    /// os blocos registrados no HAL por addListener, para o removeListener tirar os mesmos
    private var _ouvintes: [AudioObjectPropertyAddress: [(DispatchQueue?, AudioObjectPropertyListenerBlock)]] = [:]

    public var delegates: [any PropertyListenerDelegate] {
        get { _trava.lock(); defer { _trava.unlock() }; return _delegados }
        set(newDelegates) { _trava.lock(); _delegados = newDelegates; _trava.unlock() }
    }

    public init(id: AudioObjectID) { self.id = id }

    deinit {
        for (a, l) in _ouvintes {
            var e = a
            for (q, b) in l { _ = AudioObjectRemovePropertyListenerBlock(id, &e, q, b) }
        }
    }

    // ------------------------------------------------ acesso às propriedades

    open func hasProperty(address: AudioObjectPropertyAddress) -> Bool {
        var a = address
        return AudioObjectHasProperty(id, &a)
    }

    open func isPropertySettable(address: AudioObjectPropertyAddress) throws -> Bool {
        var a = address
        var s: DarwinBoolean = false
        try _caCheck(AudioObjectIsPropertySettable(id, &a, &s))
        return s.boolValue
    }

    open func propertyDataSize(address: AudioObjectPropertyAddress, qualifier: Data? = nil) throws -> Int {
        var a = address
        var n: UInt32 = 0
        let q = qualifier ?? Data()
        try q.withUnsafeBytes { qb in
            try _caCheck(AudioObjectGetPropertyDataSize(id, &a, UInt32(qb.count), qb.count > 0 ? qb.baseAddress : nil, &n))
        }
        return Int(n)
    }

    open func propertyData(address: AudioObjectPropertyAddress, qualifier: Data? = nil) throws -> Data {
        let n = try propertyDataSize(address: address, qualifier: qualifier)
        var a = address
        var d = Data(count: max(n, 1))
        var sz = UInt32(n)
        let q = qualifier ?? Data()
        try q.withUnsafeBytes { qb in
            try d.withUnsafeMutableBytes { db in
                try _caCheck(AudioObjectGetPropertyData(id, &a, UInt32(qb.count), qb.count > 0 ? qb.baseAddress : nil,
                                                        &sz, db.baseAddress!))
            }
        }
        return d.prefix(Int(sz))
    }

    open func setPropertyData(address: AudioObjectPropertyAddress, qualifier: Data? = nil, data: Data) throws {
        var a = address
        let q = qualifier ?? Data()
        let v = data.isEmpty ? Data(count: 1) : data
        try q.withUnsafeBytes { qb in
            try v.withUnsafeBytes { db in
                try _caCheck(AudioObjectSetPropertyData(id, &a, UInt32(qb.count), qb.count > 0 ? qb.baseAddress : nil,
                                                        UInt32(data.count), db.baseAddress!))
            }
        }
    }

    /// escreve e devolve em `data` o valor que o HAL ficou de fato (a taxa ou o tamanho de buffer ajustados)
    open func setPropertyData(address: AudioObjectPropertyAddress, qualifier: Data? = nil, data: inout Data) async throws {
        try setPropertyData(address: address, qualifier: qualifier, data: data)
        if let lido = try? propertyData(address: address, qualifier: qualifier) { data = lido }
    }

    open func addListener(forProperties properties: [AudioObjectPropertyAddress], dispatchQueue: dispatch_queue_t? = nil) throws {
        for p in properties {
            var a = p
            let bloco: AudioObjectPropertyListenerBlock = { [weak self] n, enderecos in
                guard let self else { return }
                let lista = Array(UnsafeBufferPointer(start: enderecos, count: Int(n)))
                for d in self.delegates { d.propertiesChanged(properties: lista) }
            }
            try _caCheck(AudioObjectAddPropertyListenerBlock(id, &a, dispatchQueue, bloco))
            _trava.lock()
            _ouvintes[p, default: []].append((dispatchQueue, bloco))
            _trava.unlock()
        }
    }

    open func removeListener(forProperties properties: [AudioObjectPropertyAddress], dispatchQueue: dispatch_queue_t? = nil) throws {
        for p in properties {
            _trava.lock()
            var l = _ouvintes[p] ?? []
            let i = l.firstIndex { $0.0 === dispatchQueue }
            let par = i.map { l.remove(at: $0) }
            _ouvintes[p] = l.isEmpty ? nil : l
            _trava.unlock()
            guard let par else { throw AudioHardwareError(Int32(bitPattern: _ca.eIllegalOperation)) }
            var a = p
            try _caCheck(AudioObjectRemovePropertyListenerBlock(id, &a, par.0, par.1))
        }
    }

    // ------------------------------------------------ propriedades de todo AudioObject

    open var baseClassID: AudioClassID { get throws { try _u32("bcls") } }
    open var classID: AudioClassID { get throws { try _u32("clas") } }
    open var owner: AudioHardwareObject? { get throws { let o: UInt32 = try _u32("stdv"); return o == 0 ? nil : AudioHardwareObject(id: o) } }
    open var name: String { get throws { try _str("lnam") } }
    open var modelName: String { get throws { try _str("lmod") } }
    open var manufacturer: String { get throws { try _str("lmak") } }
    open var ownedObjects: [AudioHardwareObject] { get throws { try _ids("ownd").map { AudioHardwareObject(id: $0) } } }
    open var isIdentifying: Bool { get throws { try _u32("iden") != 0 } }
    open var serialNumber: String { get throws { try _str("snum") } }
    open var firmwareVersion: String { get throws { try _str("fwvn") } }
    open var creatorBundleID: String { get throws { try _str("oplg") } }

    open func setName(_ name: String) throws { try _setStr("lnam", name) }
    open func setIsIdentifying(_ isIdentifying: Bool) throws { try _set("iden", UInt32(isIdentifying ? 1 : 0)) }
    open func setCreatorBundleID(_ ID: String) throws { try _setStr("oplg", ID) }
}

// ---------------------------------------------------------------- leitura tipada (interno)

@available(macOS 15.0, *)
extension AudioHardwareObject {
    @inline(__always) internal func _end(_ s: StaticString, _ scope: UInt32 = _ca.global, _ e: UInt32 = 0) -> AudioObjectPropertyAddress {
        AudioObjectPropertyAddress(mSelector: _ca.fcc(s), mScope: scope, mElement: e)
    }

    /// um valor de tamanho fixo; o qualificador vai como bytes crus
    internal func _get<T>(_ a: AudioObjectPropertyAddress, _ ini: T, qualifier: UnsafeRawBufferPointer? = nil) throws -> T {
        var a = a
        var v = ini
        var sz = UInt32(MemoryLayout<T>.size)
        try withUnsafeMutableBytes(of: &v) { b in
            try _caCheck(AudioObjectGetPropertyData(id, &a, UInt32(qualifier?.count ?? 0), qualifier?.baseAddress, &sz, b.baseAddress!))
        }
        return v
    }

    internal func _set<T>(_ a: AudioObjectPropertyAddress, _ v: T) throws {
        var a = a
        var v = v
        try withUnsafeBytes(of: &v) { b in
            try _caCheck(AudioObjectSetPropertyData(id, &a, 0, nil, UInt32(b.count), b.baseAddress!))
        }
    }
    internal func _set<T>(_ s: StaticString, _ v: T, _ scope: UInt32 = _ca.global) throws { try _set(_end(s, scope), v) }

    internal func _u32(_ s: StaticString, _ scope: UInt32 = _ca.global) throws -> UInt32 { try _get(_end(s, scope), UInt32(0)) }
    internal func _f32(_ s: StaticString, _ scope: UInt32 = _ca.global) throws -> Float { try _get(_end(s, scope), Float(0)) }
    internal func _f64(_ s: StaticString, _ scope: UInt32 = _ca.global) throws -> Double { try _get(_end(s, scope), Double(0)) }
    internal func _bool(_ s: StaticString, _ scope: UInt32 = _ca.global) throws -> Bool { try _u32(s, scope) != 0 }

    /// um vetor de T (o tamanho sai de AudioObjectGetPropertyDataSize)
    internal func _arr<T>(_ a: AudioObjectPropertyAddress, _ zero: T, qualifier: UnsafeRawBufferPointer? = nil) throws -> [T] {
        var a = a
        var n: UInt32 = 0
        try _caCheck(AudioObjectGetPropertyDataSize(id, &a, UInt32(qualifier?.count ?? 0), qualifier?.baseAddress, &n))
        let k = Int(n) / MemoryLayout<T>.stride
        if k == 0 { return [] }
        var v = [T](repeating: zero, count: k)
        var sz = UInt32(k * MemoryLayout<T>.stride)
        try v.withUnsafeMutableBytes { b in
            try _caCheck(AudioObjectGetPropertyData(id, &a, UInt32(qualifier?.count ?? 0), qualifier?.baseAddress, &sz, b.baseAddress!))
        }
        return Array(v.prefix(Int(sz) / MemoryLayout<T>.stride))
    }
    internal func _ids(_ s: StaticString, _ scope: UInt32 = _ca.global) throws -> [AudioObjectID] { try _arr(_end(s, scope), AudioObjectID(0)) }

    /// um objeto CF/ObjC devolvido com +1 (CFString, CFURL, CFDictionary, CFArray, CATapDescription, os_workgroup)
    internal func _objeto(_ a: AudioObjectPropertyAddress, qualifier: UnsafeRawBufferPointer? = nil) throws -> AnyObject? {
        let p: UnsafeMutableRawPointer? = try _get(a, nil, qualifier: qualifier)
        guard let p else { return nil }
        return Unmanaged<AnyObject>.fromOpaque(p).takeRetainedValue()
    }
    internal func _str(_ s: StaticString, _ scope: UInt32 = _ca.global) throws -> String {
        guard let o = try _objeto(_end(s, scope)) as? NSString else { return "" }
        return _caSw(o)
    }
    internal func _setObjeto(_ a: AudioObjectPropertyAddress, _ o: AnyObject) throws {
        let p = Unmanaged.passUnretained(o).toOpaque()
        try withExtendedLifetime(o) { try _set(a, p) }
    }
    internal func _setStr(_ s: StaticString, _ v: String, _ scope: UInt32 = _ca.global) throws { try _setObjeto(_end(s, scope), v._bridgeToObjectiveC()) }

    /// tradução por qualificador CFString (UID ou bundle id) -> AudioObjectID; 0 = não existe
    internal func _traduz(_ s: StaticString, _ chave: String) throws -> AudioObjectID {
        let ns = chave._bridgeToObjectiveC()
        var ref = Unmanaged.passUnretained(ns).toOpaque()
        return try withExtendedLifetime(ns) {
            try withUnsafeBytes(of: &ref) { q in try _get(_end(s), AudioObjectID(0), qualifier: q) }
        }
    }
}

// ---------------------------------------------------------------- fábrica de objetos por classe

@available(macOS 15.0, *)
internal func _caDispositivo(_ i: AudioObjectID) -> AudioHardwareDevice {
    let o = AudioHardwareObject(id: i)
    if let c = try? o.classID, c == _ca.cAggregate { return AudioHardwareAggregateDevice(id: i) }
    return AudioHardwareDevice(id: i)
}

/// um relógio: dispositivo se o HAL disser que é um (classe ou classe base 'adev'), senão AudioHardwareClock
@available(macOS 15.0, *)
internal func _caRelogio(_ i: AudioObjectID) -> AudioHardwareClock {
    let o = AudioHardwareObject(id: i)
    let c = (try? o.classID) ?? 0, b = (try? o.baseClassID) ?? 0
    if c == _ca.cAggregate { return AudioHardwareAggregateDevice(id: i) }
    if c == _ca.cDevice || b == _ca.cDevice { return AudioHardwareDevice(id: i) }
    return AudioHardwareClock(id: i)
}
