// mOS — overlay Swift do CMBlockBuffer (onda 8 da cobertura do SDK): CMBlockBuffer.Flags, CMBlockBufferProtocol e
// CMBlockBuffer.Slice com os subscripts de faixa, os inits de _CMBlockBufferInitTrampoline, append/makeContiguous e o
// acesso aos bytes, com as assinaturas do .swiftinterface da Apple. Por baixo, as funções CMBlockBuffer* do libSystem
// (openbot_cm.c), declaradas em include/CoreMedia_onda8.h. O overlay do CoreMedia é compilado sem o Foundation: o que
// pede Data (dataBytes(), init(Data)) e os NSError de CMBlockBuffer.Error ficam de fora.
import CoreFoundation

// os códigos de CMBlockBuffer.h
internal let _cmBlockBufferStructureAllocationFailed: Int32 = -12700
internal let _cmBlockBufferBlockAllocationFailed: Int32 = -12701
internal let _cmBlockBufferBadCustomBlockSource: Int32 = -12702
internal let _cmBlockBufferBadOffsetParameter: Int32 = -12703
internal let _cmBlockBufferBadLengthParameter: Int32 = -12704
internal let _cmBlockBufferBadPointerParameter: Int32 = -12705
internal let _cmBlockBufferEmptyBBuf: Int32 = -12706
internal let _cmBlockBufferUnallocatedBlock: Int32 = -12707
internal let _cmBlockBufferInsufficientSpace: Int32 = -12708

// ---------------------------------------------------------------- Flags

extension CMBlockBuffer {
    public struct Flags: OptionSet, Sendable {
        public let rawValue: UInt32
        public init(rawValue: UInt32) { self.rawValue = rawValue }
        public static let assureMemoryNow = Flags(rawValue: UInt32(kCMBlockBufferAssureMemoryNowFlag))
        public static let alwaysCopyData = Flags(rawValue: UInt32(kCMBlockBufferAlwaysCopyDataFlag))
        public static let dontOptimizeDepth = Flags(rawValue: UInt32(kCMBlockBufferDontOptimizeDepthFlag))
        public static let permitEmptyReference = Flags(rawValue: UInt32(kCMBlockBufferPermitEmptyReferenceFlag))
        public typealias ArrayLiteralElement = Flags
        public typealias Element = Flags
        public typealias RawValue = UInt32
    }

    public typealias CustomBlockAllocator = (Int) -> UnsafeMutableRawPointer?
    public typealias CustomBlockDeallocator = (UnsafeMutableRawPointer, Int) -> Void

    public class var typeID: CFTypeID { CMBlockBufferGetTypeID() }

    public var isEmpty: Bool { CMBlockBufferIsEmpty(self) }
}

// ---------------------------------------------------------------- bloco de origem custom (allocator/deallocator Swift)

/// os fechamentos Swift de um CMBlockBufferCustomBlockSource; o refCon leva uma referência, solta no FreeBlock
internal final class _CMBlockSourceBox {
    let aloca: CMBlockBuffer.CustomBlockAllocator?
    let libera: CMBlockBuffer.CustomBlockDeallocator
    init(aloca: CMBlockBuffer.CustomBlockAllocator?, libera: @escaping CMBlockBuffer.CustomBlockDeallocator) {
        self.aloca = aloca
        self.libera = libera
    }
}

internal func _cmBlockSource(_ box: _CMBlockSourceBox) -> CMBlockBufferCustomBlockSource {
    CMBlockBufferCustomBlockSource(
        version: 0,
        AllocateBlock: { ref, n in
            guard let ref else { return nil }
            let b = Unmanaged<_CMBlockSourceBox>.fromOpaque(ref).takeUnretainedValue()
            return b.aloca?(n)
        },
        FreeBlock: { ref, mem, n in
            guard let ref else { return }
            let b = Unmanaged<_CMBlockSourceBox>.fromOpaque(ref).takeRetainedValue()
            b.libera(mem, n)
        },
        refCon: Unmanaged.passRetained(box).toOpaque())
}

/// cria com um bloco de origem custom; se o libSystem copiou os bytes (não guardou o bloco do chamador), o bloco do
/// chamador já não é usado e o deallocator roda na hora, como rodaria quando o CMBlockBuffer soltasse o bloco
internal func _cmCriarComOrigem(memoria: UnsafeMutableRawPointer?, tamanho: Int, deslocamento: Int, comprimento: Int,
                                flags: CMBlockBuffer.Flags, aloca: CMBlockBuffer.CustomBlockAllocator?,
                                libera: @escaping CMBlockBuffer.CustomBlockDeallocator,
                                em destino: CMBlockBuffer?) throws -> CMBlockBuffer? {
    let box = _CMBlockSourceBox(aloca: aloca, libera: libera)
    var src = _cmBlockSource(box)
    var out: CMBlockBuffer?
    let st: OSStatus
    if let destino {
        st = CMBlockBufferAppendMemoryBlock(destino, memoria, tamanho, nil, &src, deslocamento, comprimento,
                                            flags.rawValue)
    } else {
        st = CMBlockBufferCreateWithMemoryBlock(nil, memoria, tamanho, nil, &src, deslocamento, comprimento,
                                                flags.rawValue, &out)
    }
    if st != 0 {
        // o bloco não entrou: solta a referência do refCon sem chamar o deallocator (o bloco segue do chamador)
        Unmanaged<_CMBlockSourceBox>.fromOpaque(src.refCon!).release()
        throw _CMOSStatusError(status: st)
    }
    if let memoria {
        let alvo = destino ?? out!
        let total = CMBlockBufferGetDataLength(alvo)
        let ini = destino == nil ? 0 : total - comprimento
        var p: UnsafeMutablePointer<CChar>?
        if comprimento > 0, CMBlockBufferGetDataPointer(alvo, ini, nil, nil, &p) == 0,
           let p, UnsafeMutableRawPointer(p) != memoria + deslocamento {
            Unmanaged<_CMBlockSourceBox>.fromOpaque(src.refCon!).takeRetainedValue().libera(memoria, tamanho)
        }
    }
    return out
}

// ---------------------------------------------------------------- CMBlockBufferProtocol e Slice

public protocol CMBlockBufferProtocol {
    var owner: CMBlockBuffer { get }
    var startIndex: Int { get }
    var endIndex: Int { get }
}

extension CMBlockBuffer {
    public struct Slice {
        internal let _owner: CMBlockBuffer
        internal let _inicio: Int
        internal let _fim: Int
        internal init(_ owner: CMBlockBuffer, _ inicio: Int, _ fim: Int) {
            _owner = owner
            _inicio = inicio
            _fim = fim
        }
    }
}

extension CMBlockBuffer.Slice: @unchecked Sendable {}

extension CMBlockBuffer.Slice: CMBlockBufferProtocol {
    public var owner: CMBlockBuffer { _owner }
    public var startIndex: Int { _inicio }
    public var endIndex: Int { _fim }
}

extension CMBlockBuffer: CMBlockBufferProtocol {
    public var owner: CMBlockBuffer { self }
    public var startIndex: Int { 0 }
    public var endIndex: Int { CMBlockBufferGetDataLength(self) }
}

extension CMBlockBufferProtocol {
    internal func _fatia(_ a: Int, _ b: Int) -> CMBlockBuffer.Slice {
        precondition(a >= startIndex && a <= b && b <= endIndex, "CMBlockBuffer: faixa fora dos limites")
        return CMBlockBuffer.Slice(owner, a, b)
    }

    public subscript(bounds: ClosedRange<Int>) -> CMBlockBuffer.Slice { _fatia(bounds.lowerBound, bounds.upperBound + 1) }
    public subscript(bounds: Range<Int>) -> CMBlockBuffer.Slice { _fatia(bounds.lowerBound, bounds.upperBound) }
    public subscript(bounds: PartialRangeUpTo<Int>) -> CMBlockBuffer.Slice { _fatia(startIndex, bounds.upperBound) }
    public subscript(bounds: PartialRangeThrough<Int>) -> CMBlockBuffer.Slice {
        _fatia(startIndex, bounds.upperBound + 1)
    }
    public subscript(bounds: PartialRangeFrom<Int>) -> CMBlockBuffer.Slice { _fatia(bounds.lowerBound, endIndex) }
    public subscript(bounds: UnboundedRange) -> CMBlockBuffer.Slice { _fatia(startIndex, endIndex) }

    public var dataLength: Int { endIndex - startIndex }

    public var isContiguous: Bool { CMBlockBufferIsRangeContiguous(owner, startIndex, dataLength) }

    public func makeContiguous(allocator: CFAllocator? = kCFAllocatorDefault, flags: CMBlockBuffer.Flags = [])
        throws -> CMBlockBuffer {
        var out: CMBlockBuffer?
        try _cmCheck(CMBlockBufferCreateContiguous(nil, owner, allocator, nil, startIndex, dataLength, flags.rawValue,
                                                   &out))
        guard let out else { throw _CMOSStatusError(status: _cmBlockBufferStructureAllocationFailed) }
        return out
    }

    public func makeContiguous(allocator: @escaping CMBlockBuffer.CustomBlockAllocator,
                               deallocator: @escaping CMBlockBuffer.CustomBlockDeallocator,
                               flags: CMBlockBuffer.Flags = []) throws -> CMBlockBuffer {
        var src = _cmBlockSource(_CMBlockSourceBox(aloca: allocator, libera: deallocator))
        var out: CMBlockBuffer?
        let st = CMBlockBufferCreateContiguous(nil, owner, nil, &src, startIndex, dataLength, flags.rawValue, &out)
        if st != 0 {
            Unmanaged<_CMBlockSourceBox>.fromOpaque(src.refCon!).release()
            throw _CMOSStatusError(status: st)
        }
        guard let out else { throw _CMOSStatusError(status: _cmBlockBufferStructureAllocationFailed) }
        return out
    }

    public func withContiguousStorage<R>(_ body: (UnsafeRawBufferPointer) throws -> R) throws -> R {
        let n = dataLength
        let fonte: CMBlockBuffer
        let ini: Int
        if isContiguous {
            fonte = owner
            ini = startIndex
        } else {
            fonte = try makeContiguous()
            ini = 0
        }
        if n == 0 { return try body(UnsafeRawBufferPointer(start: nil, count: 0)) }
        var p: UnsafeMutablePointer<CChar>?
        try _cmCheck(CMBlockBufferGetDataPointer(fonte, ini, nil, nil, &p))
        guard let p else { throw _CMOSStatusError(status: _cmBlockBufferUnallocatedBlock) }
        return try withExtendedLifetime(fonte) { try body(UnsafeRawBufferPointer(start: p, count: n)) }
    }

    public func copyDataBytes(to destination: UnsafeMutableRawBufferPointer) throws {
        let n = dataLength
        if n == 0 { return }
        guard let d = destination.baseAddress else { throw _CMOSStatusError(status: _cmBlockBufferBadPointerParameter) }
        guard destination.count >= n else { throw _CMOSStatusError(status: _cmBlockBufferInsufficientSpace) }
        try _cmCheck(CMBlockBufferCopyDataBytes(owner, startIndex, n, d))
    }

    public func replaceDataBytes(with sourceBytes: UnsafeRawBufferPointer) throws {
        if sourceBytes.isEmpty { return }
        guard sourceBytes.count <= dataLength else { throw _CMOSStatusError(status: _cmBlockBufferInsufficientSpace) }
        try _cmCheck(CMBlockBufferReplaceDataBytes(sourceBytes.baseAddress!, owner, startIndex, sourceBytes.count))
    }

    public func fillDataBytes(with fillByte: UInt8) throws {
        if dataLength == 0 { return }
        try _cmCheck(CMBlockBufferFillDataBytes(CChar(bitPattern: fillByte), owner, startIndex, dataLength))
    }
}

// ---------------------------------------------------------------- inits

public protocol _CMBlockBufferInitTrampoline: _CMInitTrampoline where Self.T == CMBlockBuffer {}

internal func _cmBloco(_ corpo: (UnsafeMutablePointer<CMBlockBuffer?>) -> OSStatus) throws -> CMBlockBuffer {
    var out: CMBlockBuffer?
    try _cmCheck(corpo(&out))
    guard let out else { throw _CMOSStatusError(status: _cmBlockBufferStructureAllocationFailed) }
    return out
}

extension _CMBlockBufferInitTrampoline {
    public init(capacity: Int = 0, flags: CMBlockBuffer.Flags = []) throws {
        guard capacity >= 0, capacity <= Int(UInt32.max) else {
            throw _CMOSStatusError(status: _cmBlockBufferBadLengthParameter)
        }
        self.init(referencing: try _cmBloco { CMBlockBufferCreateEmpty(nil, UInt32(capacity), flags.rawValue, $0) })
    }

    public init(buffer: UnsafeMutableRawBufferPointer, allocator: CFAllocator? = kCFAllocatorDefault,
                flags: CMBlockBuffer.Flags = []) throws {
        self.init(referencing: try _cmBloco {
            CMBlockBufferCreateWithMemoryBlock(nil, buffer.baseAddress, buffer.count, allocator, nil, 0, buffer.count,
                                               flags.rawValue, $0)
        })
    }

    public init(buffer: Swift.Slice<UnsafeMutableRawBufferPointer>, allocator: CFAllocator? = kCFAllocatorDefault,
                flags: CMBlockBuffer.Flags = []) throws {
        self.init(referencing: try _cmBloco {
            CMBlockBufferCreateWithMemoryBlock(nil, buffer.base.baseAddress, buffer.base.count, allocator, nil,
                                               buffer.startIndex, buffer.count, flags.rawValue, $0)
        })
    }

    public init(length: Int, allocator: CFAllocator? = kCFAllocatorDefault, range: Range<Int>? = nil,
                flags: CMBlockBuffer.Flags = []) throws {
        let r = range ?? 0..<length
        guard r.lowerBound >= 0, r.upperBound <= length else {
            throw _CMOSStatusError(status: _cmBlockBufferBadOffsetParameter)
        }
        self.init(referencing: try _cmBloco {
            CMBlockBufferCreateWithMemoryBlock(nil, nil, length, allocator, nil, r.lowerBound, r.count,
                                               flags.rawValue, $0)
        })
    }

    public init(buffer: UnsafeMutableRawBufferPointer, deallocator: @escaping CMBlockBuffer.CustomBlockDeallocator,
                flags: CMBlockBuffer.Flags = []) throws {
        let b = try _cmCriarComOrigem(memoria: buffer.baseAddress, tamanho: buffer.count, deslocamento: 0,
                                      comprimento: buffer.count, flags: flags, aloca: nil, libera: deallocator,
                                      em: nil)
        self.init(referencing: b!)
    }

    public init(buffer: Swift.Slice<UnsafeMutableRawBufferPointer>,
                deallocator: @escaping CMBlockBuffer.CustomBlockDeallocator, flags: CMBlockBuffer.Flags = []) throws {
        let b = try _cmCriarComOrigem(memoria: buffer.base.baseAddress, tamanho: buffer.base.count,
                                      deslocamento: buffer.startIndex, comprimento: buffer.count, flags: flags,
                                      aloca: nil, libera: deallocator, em: nil)
        self.init(referencing: b!)
    }

    public init(length: Int, allocator: @escaping CMBlockBuffer.CustomBlockAllocator,
                deallocator: @escaping CMBlockBuffer.CustomBlockDeallocator, range: Range<Int>? = nil,
                flags: CMBlockBuffer.Flags = []) throws {
        let r = range ?? 0..<length
        guard r.lowerBound >= 0, r.upperBound <= length else {
            throw _CMOSStatusError(status: _cmBlockBufferBadOffsetParameter)
        }
        let b = try _cmCriarComOrigem(memoria: nil, tamanho: length, deslocamento: r.lowerBound, comprimento: r.count,
                                      flags: flags, aloca: allocator, libera: deallocator, em: nil)
        self.init(referencing: b!)
    }

    public init<T>(bufferReference: T, flags: CMBlockBuffer.Flags = []) throws where T: CMBlockBufferProtocol {
        self.init(referencing: try _cmBloco {
            CMBlockBufferCreateWithBufferReference(nil, bufferReference.owner, bufferReference.startIndex,
                                                   bufferReference.dataLength, flags.rawValue, $0)
        })
    }
}

extension CMBlockBuffer: _CMBlockBufferInitTrampoline {
    public typealias T = CMBlockBuffer
}

// ---------------------------------------------------------------- append, memória, bytes mutáveis

extension CMBlockBuffer {
    public func append(length: Int, allocator: CFAllocator? = kCFAllocatorDefault, range: Range<Int>? = nil,
                       flags: CMBlockBuffer.Flags = []) throws {
        let r = range ?? 0..<length
        guard r.lowerBound >= 0, r.upperBound <= length else {
            throw _CMOSStatusError(status: _cmBlockBufferBadOffsetParameter)
        }
        try _cmCheck(CMBlockBufferAppendMemoryBlock(self, nil, length, allocator, nil, r.lowerBound, r.count,
                                                    flags.rawValue))
    }

    public func append(buffer: UnsafeMutableRawBufferPointer, allocator: CFAllocator? = kCFAllocatorDefault,
                       flags: CMBlockBuffer.Flags = []) throws {
        try _cmCheck(CMBlockBufferAppendMemoryBlock(self, buffer.baseAddress, buffer.count, allocator, nil, 0,
                                                    buffer.count, flags.rawValue))
    }

    public func append(buffer: Swift.Slice<UnsafeMutableRawBufferPointer>,
                       allocator: CFAllocator? = kCFAllocatorDefault, flags: CMBlockBuffer.Flags = []) throws {
        try _cmCheck(CMBlockBufferAppendMemoryBlock(self, buffer.base.baseAddress, buffer.base.count, allocator, nil,
                                                    buffer.startIndex, buffer.count, flags.rawValue))
    }

    public func append(length: Int, allocator: @escaping CMBlockBuffer.CustomBlockAllocator,
                       deallocator: @escaping CMBlockBuffer.CustomBlockDeallocator, range: Range<Int>? = nil,
                       flags: CMBlockBuffer.Flags = []) throws {
        let r = range ?? 0..<length
        guard r.lowerBound >= 0, r.upperBound <= length else {
            throw _CMOSStatusError(status: _cmBlockBufferBadOffsetParameter)
        }
        _ = try _cmCriarComOrigem(memoria: nil, tamanho: length, deslocamento: r.lowerBound, comprimento: r.count,
                                  flags: flags, aloca: allocator, libera: deallocator, em: self)
    }

    public func append(buffer: UnsafeMutableRawBufferPointer,
                       deallocator: @escaping CMBlockBuffer.CustomBlockDeallocator,
                       flags: CMBlockBuffer.Flags = []) throws {
        _ = try _cmCriarComOrigem(memoria: buffer.baseAddress, tamanho: buffer.count, deslocamento: 0,
                                  comprimento: buffer.count, flags: flags, aloca: nil, libera: deallocator, em: self)
    }

    public func append(buffer: Swift.Slice<UnsafeMutableRawBufferPointer>,
                       deallocator: @escaping CMBlockBuffer.CustomBlockDeallocator,
                       flags: CMBlockBuffer.Flags = []) throws {
        _ = try _cmCriarComOrigem(memoria: buffer.base.baseAddress, tamanho: buffer.base.count,
                                  deslocamento: buffer.startIndex, comprimento: buffer.count, flags: flags,
                                  aloca: nil, libera: deallocator, em: self)
    }

    public func append<T>(bufferReference: T, flags: CMBlockBuffer.Flags = []) throws where T: CMBlockBufferProtocol {
        try _cmCheck(CMBlockBufferAppendBufferReference(self, bufferReference.owner, bufferReference.startIndex,
                                                        bufferReference.dataLength, flags.rawValue))
    }

    public func assureBlockMemory() throws {
        try _cmCheck(CMBlockBufferAssureBlockMemory(self))
    }

    /// os bytes do bloco que contém `offset`, até o fim desse bloco (no mOS o CMBlockBuffer é um bloco só)
    public func withUnsafeMutableBytes<R>(atOffset offset: Int = 0, _ body: (UnsafeMutableRawBufferPointer) throws -> R)
        throws -> R {
        var n = 0
        var p: UnsafeMutablePointer<CChar>?
        try _cmCheck(CMBlockBufferGetDataPointer(self, offset, &n, nil, &p))
        return try body(UnsafeMutableRawBufferPointer(start: p, count: p == nil ? 0 : n))
    }
}
