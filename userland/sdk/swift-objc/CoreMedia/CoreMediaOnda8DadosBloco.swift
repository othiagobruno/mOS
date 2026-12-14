// mOS — overlay Swift de CMReadOnlyDataBlockBuffer e CMMutableDataBlockBuffer (onda 8 da cobertura do SDK), os tipos
// de valor do macOS 26 sobre o CMBlockBuffer, com as assinaturas do .swiftinterface da Apple. Os dois são coleções de
// bytes (RandomAccessCollection, Index Int); o CMMutableDataBlockBuffer é ~Copyable. Por baixo, as funções
// CMBlockBuffer* do libSystem (openbot_cm.c). O overlay do CoreMedia é compilado sem o Foundation: a conformidade a
// DataProtocol/ContiguousBytes, init(Data) e replaceSubrange(_:with: some DataProtocol) ficam de fora, e as
// attachments pedem o overlay do CoreVideo (CVAttachmentAccess), que o mOS não tem.
import CoreFoundation
import Dispatch

// ---------------------------------------------------------------- apoio

/// um CMBlockBuffer novo que referencia [ini, ini+n) de `bb` (vazio se n == 0)
internal func _cmReferencia(_ bb: CMBlockBuffer, _ ini: Int, _ n: Int) -> CMBlockBuffer {
    var out: CMBlockBuffer?
    if n > 0 {
        _ = CMBlockBufferCreateWithBufferReference(nil, bb, ini, n, 0, &out)
    }
    if out == nil { _ = CMBlockBufferCreateEmpty(nil, 0, 0, &out) }
    return out!
}

/// o ponteiro dos bytes de [ini, ini+n) quando a faixa é contígua
internal func _cmPonteiro(_ bb: CMBlockBuffer, _ ini: Int, _ n: Int) -> UnsafeMutableRawPointer? {
    guard n > 0, CMBlockBufferIsRangeContiguous(bb, ini, n) else { return nil }
    var lenAt = 0
    var p: UnsafeMutablePointer<CChar>?
    guard CMBlockBufferGetDataPointer(bb, ini, &lenAt, nil, &p) == 0, lenAt >= n, let p else { return nil }
    return UnsafeMutableRawPointer(p)
}

internal func _cmByte(_ bb: CMBlockBuffer, _ i: Int) -> UInt8 {
    var b: UInt8 = 0
    let st = CMBlockBufferCopyDataBytes(bb, i, 1, &b)
    precondition(st == 0, "CMBlockBuffer: índice fora dos limites")
    return b
}

/// um bloco com o conteúdo da AudioBufferList, buffer depois de buffer
internal func _cmBlocoDeAudio(_ lista: UnsafePointer<AudioBufferList>) -> CMBlockBuffer {
    let n = Int(lista.pointee.mNumberBuffers)
    let base = UnsafeRawPointer(lista) + MemoryLayout<AudioBufferList>.offset(of: \AudioBufferList.mBuffers)!
    let bufs = UnsafeBufferPointer(start: base.assumingMemoryBound(to: AudioBuffer.self), count: n)
    let total = bufs.reduce(0) { $0 + Int($1.mDataByteSize) }
    var out: CMBlockBuffer?
    _ = CMBlockBufferCreateWithMemoryBlock(nil, nil, total, nil, nil, 0, total, UInt32(kCMBlockBufferAssureMemoryNowFlag),
                                           &out)
    if out == nil { _ = CMBlockBufferCreateEmpty(nil, 0, 0, &out) }
    var off = 0
    for b in bufs {
        let k = Int(b.mDataByteSize)
        if k > 0, let d = b.mData { _ = CMBlockBufferReplaceDataBytes(d, out!, off, k) }
        off += k
    }
    return out!
}

// ---------------------------------------------------------------- CMReadOnlyDataBlockBuffer

public struct CMReadOnlyDataBlockBuffer: @unchecked Sendable {
    internal var _bb: CMBlockBuffer
    internal var _ini: Int
    internal var _fim: Int

    internal init(_bb: CMBlockBuffer, _ini: Int, _fim: Int) {
        self._bb = _bb
        self._ini = _ini
        self._fim = _fim
    }

    public init(unsafeBlockBuffer: sending CMBlockBuffer) {
        self.init(_bb: unsafeBlockBuffer, _ini: 0, _fim: CMBlockBufferGetDataLength(unsafeBlockBuffer))
    }

    public init(subBlockCapacity: Int = 0) {
        var out: CMBlockBuffer?
        _ = CMBlockBufferCreateEmpty(nil, UInt32(clamping: Swift.max(0, subBlockCapacity)), 0, &out)
        if out == nil { _ = CMBlockBufferCreateEmpty(nil, 0, 0, &out) }
        self.init(_bb: out!, _ini: 0, _fim: 0)
    }

    public init(_ source: consuming CMMutableDataBlockBuffer) {
        let bb = source._bb
        self.init(_bb: bb, _ini: 0, _fim: CMBlockBufferGetDataLength(bb))
    }

    public init(_ dispatchData: DispatchData) {
        let n = dispatchData.count
        var out: CMBlockBuffer?
        _ = CMBlockBufferCreateWithMemoryBlock(nil, nil, n, nil, nil, 0, n, UInt32(kCMBlockBufferAssureMemoryNowFlag),
                                               &out)
        if out == nil { _ = CMBlockBufferCreateEmpty(nil, 0, 0, &out) }
        if n > 0, let p = _cmPonteiro(out!, 0, n) {
            dispatchData.copyBytes(to: UnsafeMutableRawBufferPointer(start: p, count: n), count: n)
        }
        self.init(_bb: out!, _ini: 0, _fim: CMBlockBufferGetDataLength(out!))
    }

    /// o CMBlockBuffer com exatamente os bytes desta coleção
    internal var _blocoExato: CMBlockBuffer {
        if _ini == 0, _fim == CMBlockBufferGetDataLength(_bb) { return _bb }
        return _cmReferencia(_bb, _ini, _fim - _ini)
    }

    public func withUnsafeBlockBuffer<R: ~Copyable>(_ body: (CMBlockBuffer) throws -> sending R) rethrows -> sending R {
        try body(_blocoExato)
    }

    public var isContiguous: Bool { _fim == _ini || CMBlockBufferIsRangeContiguous(_bb, _ini, _fim - _ini) }

    public func withContiguousStorageIfAvailable<R>(_ body: (UnsafeRawBufferPointer) throws -> sending R) rethrows
        -> sending R? {
        if _fim == _ini { return try body(UnsafeRawBufferPointer(start: nil, count: 0)) }
        guard let p = _cmPonteiro(_bb, _ini, _fim - _ini) else { return nil }
        return try body(UnsafeRawBufferPointer(start: p, count: _fim - _ini))
    }

    @_disfavoredOverload
    public func withContiguousStorageIfAvailable<R>(_ body: (UnsafeBufferPointer<UInt8>) throws -> R) rethrows -> R? {
        if _fim == _ini { return try body(UnsafeBufferPointer(start: nil, count: 0)) }
        guard let p = _cmPonteiro(_bb, _ini, _fim - _ini) else { return nil }
        return try body(UnsafeBufferPointer(start: p.assumingMemoryBound(to: UInt8.self), count: _fim - _ini))
    }

    /// valor: o append monta um CMBlockBuffer novo (referência a este e ao outro) em vez de mexer no compartilhado
    internal mutating func _juntar(_ outro: CMBlockBuffer, _ ini: Int, _ n: Int, _ otimiza: Bool) {
        var novo: CMBlockBuffer?
        _ = CMBlockBufferCreateEmpty(nil, 2, 0, &novo)
        guard let novo else { return }
        let fl = otimiza ? 0 : UInt32(kCMBlockBufferDontOptimizeDepthFlag)
        if _fim > _ini { _ = CMBlockBufferAppendBufferReference(novo, _bb, _ini, _fim - _ini, fl) }
        if n > 0 { _ = CMBlockBufferAppendBufferReference(novo, outro, ini, n, fl) }
        let total = CMBlockBufferGetDataLength(novo)
        // a coleção continua com o mesmo startIndex (índices de fatia)
        _bb = _ini == 0 ? novo : _cmDeslocado(novo, _ini)
        _fim = _ini + total
    }

    public mutating func append(referenceOf other: CMReadOnlyDataBlockBuffer, optimizeDepth: Bool = true) {
        _juntar(other._bb, other._ini, other._fim - other._ini, optimizeDepth)
    }

    public mutating func append(referenceOf other: consuming CMMutableDataBlockBuffer, optimizeDepth: Bool = true) {
        let bb = other._bb
        _juntar(bb, 0, CMBlockBufferGetDataLength(bb), optimizeDepth)
    }

    public static func + (a: CMReadOnlyDataBlockBuffer, b: CMReadOnlyDataBlockBuffer) -> CMReadOnlyDataBlockBuffer {
        var r = a
        r.append(referenceOf: b)
        return r
    }

    public static func + (a: CMReadOnlyDataBlockBuffer, b: consuming CMMutableDataBlockBuffer)
        -> CMReadOnlyDataBlockBuffer {
        var r = a
        r.append(referenceOf: b)
        return r
    }

    public static func += (lhs: inout CMReadOnlyDataBlockBuffer, rhs: CMReadOnlyDataBlockBuffer) {
        lhs.append(referenceOf: rhs)
    }

    public static func += (lhs: inout CMReadOnlyDataBlockBuffer, rhs: consuming CMMutableDataBlockBuffer) {
        lhs.append(referenceOf: rhs)
    }
}

/// um bloco com `pad` bytes de folga na frente, para os índices de uma fatia seguirem valendo
internal func _cmDeslocado(_ bb: CMBlockBuffer, _ pad: Int) -> CMBlockBuffer {
    var novo: CMBlockBuffer?
    _ = CMBlockBufferCreateWithMemoryBlock(nil, nil, pad, nil, nil, 0, pad, UInt32(kCMBlockBufferAssureMemoryNowFlag),
                                           &novo)
    guard let novo else { return bb }
    let n = CMBlockBufferGetDataLength(bb)
    if n > 0 { _ = CMBlockBufferAppendBufferReference(novo, bb, 0, n, 0) }
    return novo
}

extension CMReadOnlyDataBlockBuffer: RandomAccessCollection {
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public typealias Regions = [CMReadOnlyDataBlockBuffer.BlockRegion]
    public typealias SubSequence = CMReadOnlyDataBlockBuffer
    public typealias Element = UInt8
    public typealias Iterator = IndexingIterator<CMReadOnlyDataBlockBuffer>

    public var isEmpty: Bool { _fim == _ini }
    public var count: Int { _fim - _ini }
    public var startIndex: Int { _ini }
    public var endIndex: Int { _fim }
    public var indices: Range<Int> { _ini..<_fim }

    /// no mOS o CMBlockBuffer é um bloco só: uma região (nenhuma se vazio)
    public var regions: [CMReadOnlyDataBlockBuffer.BlockRegion] {
        isEmpty ? [] : [BlockRegion(_bb: _bb, startIndex: _ini, _fim: _fim)]
    }

    public subscript(position: CMReadOnlyDataBlockBuffer.Index) -> UInt8 {
        precondition(position >= _ini && position < _fim, "CMReadOnlyDataBlockBuffer: índice fora dos limites")
        return _cmByte(_bb, position)
    }

    public subscript(range: Range<CMReadOnlyDataBlockBuffer.Index>) -> CMReadOnlyDataBlockBuffer {
        precondition(range.lowerBound >= _ini && range.upperBound <= _fim,
                     "CMReadOnlyDataBlockBuffer: faixa fora dos limites")
        return CMReadOnlyDataBlockBuffer(_bb: _bb, _ini: range.lowerBound, _fim: range.upperBound)
    }

    public struct BlockRegion: RandomAccessCollection, @unchecked Sendable {
        public typealias Index = CMReadOnlyDataBlockBuffer.Index
        public typealias Indices = CMReadOnlyDataBlockBuffer.Indices
        public typealias Regions = CollectionOfOne<CMReadOnlyDataBlockBuffer.BlockRegion>
        public typealias Element = UInt8
        public typealias Iterator = IndexingIterator<CMReadOnlyDataBlockBuffer.BlockRegion>
        public typealias SubSequence = Swift.Slice<CMReadOnlyDataBlockBuffer.BlockRegion>

        internal let _bb: CMBlockBuffer
        public let startIndex: Int
        internal let _fim: Int

        internal init(_bb: CMBlockBuffer, startIndex: Int, _fim: Int) {
            self._bb = _bb
            self.startIndex = startIndex
            self._fim = _fim
        }

        public var endIndex: Int { _fim }
        public var count: Int { _fim - startIndex }

        public subscript(position: CMReadOnlyDataBlockBuffer.BlockRegion.Index) -> UInt8 {
            precondition(position >= startIndex && position < _fim, "BlockRegion: índice fora dos limites")
            return _cmByte(_bb, position)
        }

        public var regions: CollectionOfOne<CMReadOnlyDataBlockBuffer.BlockRegion> { CollectionOfOne(self) }

        public func withUnsafeBytes<ResultType>(_ body: (UnsafeRawBufferPointer) throws -> ResultType) rethrows
            -> ResultType {
            try body(UnsafeRawBufferPointer(start: _cmPonteiro(_bb, startIndex, count), count: count))
        }

        public func withContiguousStorageIfAvailable<R>(_ body: (UnsafeBufferPointer<UInt8>) throws -> R) rethrows
            -> R? {
            let p = _cmPonteiro(_bb, startIndex, count)?.assumingMemoryBound(to: UInt8.self)
            return try body(UnsafeBufferPointer(start: p, count: p == nil ? 0 : count))
        }
    }
}

// ---------------------------------------------------------------- CMMutableDataBlockBuffer

public struct CMMutableDataBlockBuffer: ~Copyable, @unchecked Sendable {
    internal var _bb: CMBlockBuffer

    public init(unsafeBlockBuffer: sending CMBlockBuffer) {
        _bb = unsafeBlockBuffer
    }

    public struct BlockSource: Sendable {
        public var allocate: @Sendable (Int) -> UnsafeMutableRawBufferPointer
        public var deallocate: @Sendable (UnsafeMutableRawBufferPointer) -> Void

        public init(allocate: @escaping @Sendable (Int) -> UnsafeMutableRawBufferPointer,
                    deallocate: @escaping @Sendable (UnsafeMutableRawBufferPointer) -> Void) {
            self.allocate = allocate
            self.deallocate = deallocate
        }
    }

    internal static func _caixa(_ s: BlockSource) -> _CMBlockSourceBox {
        _CMBlockSourceBox(aloca: { n in s.allocate(n).baseAddress },
                          libera: { p, n in s.deallocate(UnsafeMutableRawBufferPointer(start: p, count: n)) })
    }

    /// um bloco de `n` bytes zerados, com o bloco de origem do chamador quando há
    internal static func _novo(_ n: Int, _ s: BlockSource?) -> CMBlockBuffer {
        var out: CMBlockBuffer?
        let fl = UInt32(kCMBlockBufferAssureMemoryNowFlag)
        if let s {
            var src = _cmBlockSource(_caixa(s))
            if CMBlockBufferCreateWithMemoryBlock(nil, nil, n, nil, &src, 0, n, fl, &out) != 0 {
                Unmanaged<_CMBlockSourceBox>.fromOpaque(src.refCon!).release()
            }
        } else {
            _ = CMBlockBufferCreateWithMemoryBlock(nil, nil, n, nil, nil, 0, n, fl, &out)
        }
        if out == nil { _ = CMBlockBufferCreateEmpty(nil, 0, 0, &out) }
        precondition(out != nil, "CMMutableDataBlockBuffer: sem memória para o bloco")
        if n > 0 { _ = CMBlockBufferFillDataBytes(0, out!, 0, CMBlockBufferGetDataLength(out!)) }
        return out!
    }

    public init(count: Int = 0, blockSource: CMMutableDataBlockBuffer.BlockSource? = nil) {
        _bb = CMMutableDataBlockBuffer._novo(max(0, count), blockSource)
    }

    public init(subBlockCapacity: Int, blockSource: CMMutableDataBlockBuffer.BlockSource? = nil) {
        var out: CMBlockBuffer?
        _ = CMBlockBufferCreateEmpty(nil, UInt32(clamping: Swift.max(0, subBlockCapacity)), 0, &out)
        _bb = out ?? CMMutableDataBlockBuffer._novo(0, blockSource)
    }

    public init(copying audioBuffers: UnsafePointer<AudioBufferList>,
                blockSource: CMMutableDataBlockBuffer.BlockSource? = nil) {
        let fonte = _cmBlocoDeAudio(audioBuffers)
        let n = CMBlockBufferGetDataLength(fonte)
        _bb = CMMutableDataBlockBuffer._novo(n, blockSource)
        if n > 0, let p = _cmPonteiro(fonte, 0, n) { _ = CMBlockBufferReplaceDataBytes(p, _bb, 0, n) }
    }

    public func withUnsafeBlockBuffer<R: ~Copyable>(_ body: (CMBlockBuffer) throws -> sending R) rethrows -> sending R {
        try body(_bb)
    }

    public var isEmpty: Bool { CMBlockBufferIsEmpty(_bb) }
    public var count: Int { CMBlockBufferGetDataLength(_bb) }
    public var isContiguous: Bool { count == 0 || CMBlockBufferIsRangeContiguous(_bb, 0, count) }

    public func isRangeContiguous(_ range: Range<Int>) -> Bool {
        precondition(range.lowerBound >= 0 && range.upperBound <= count, "CMMutableDataBlockBuffer: faixa fora")
        return range.isEmpty || CMBlockBufferIsRangeContiguous(_bb, range.lowerBound, range.count)
    }

    public func withContiguousStorageIfAvailable<R>(in range: Range<Int>? = nil,
                                                    _ body: (UnsafeRawBufferPointer) throws -> sending R) rethrows
        -> sending R? {
        let r = range ?? 0..<count
        precondition(r.lowerBound >= 0 && r.upperBound <= count, "CMMutableDataBlockBuffer: faixa fora")
        if r.isEmpty { return try body(UnsafeRawBufferPointer(start: nil, count: 0)) }
        guard let p = _cmPonteiro(_bb, r.lowerBound, r.count) else { return nil }
        return try body(UnsafeRawBufferPointer(start: p, count: r.count))
    }

    public mutating func withContiguousMutableStorageIfAvailable<R>(
        in range: Range<Int>? = nil, _ body: (UnsafeMutableRawBufferPointer) throws -> sending R) rethrows -> sending R? {
        let r = range ?? 0..<count
        precondition(r.lowerBound >= 0 && r.upperBound <= count, "CMMutableDataBlockBuffer: faixa fora")
        if r.isEmpty { return try body(UnsafeMutableRawBufferPointer(start: nil, count: 0)) }
        guard let p = _cmPonteiro(_bb, r.lowerBound, r.count) else { return nil }
        return try body(UnsafeMutableRawBufferPointer(start: p, count: r.count))
    }

    public func withUnsafeBlockRegions<R>(_ body: ([CMReadOnlyDataBlockBuffer.BlockRegion]) throws -> sending R)
        rethrows -> sending R {
        let n = count
        return try body(n == 0 ? [] : [CMReadOnlyDataBlockBuffer.BlockRegion(_bb: _bb, startIndex: 0, _fim: n)])
    }

    public mutating func withUnsafeMutableBlockRegions<R>(
        _ body: ([CMMutableDataBlockBuffer.BlockRegion]) throws -> sending R) rethrows -> sending R {
        let n = count
        return try body(n == 0 ? [] : [BlockRegion(_bb: _bb, startIndex: 0, _fim: n)])
    }

    public func copyBytes<R>(to destination: UnsafeMutableRawBufferPointer, from range: R)
        where R: RangeExpression, R.Bound == Int {
        let r = range.relative(to: 0..<count)
        precondition(r.lowerBound >= 0 && r.upperBound <= count, "CMMutableDataBlockBuffer: faixa fora")
        let n = Swift.min(r.count, destination.count)
        if n > 0, let d = destination.baseAddress { _ = CMBlockBufferCopyDataBytes(_bb, r.lowerBound, n, d) }
    }

    public func copyBytes(to destination: UnsafeMutableRawBufferPointer) {
        copyBytes(to: destination, from: 0..<count)
    }

    public mutating func append(referenceOf other: consuming CMMutableDataBlockBuffer, range: Range<Int>? = nil,
                                optimizeDepth: Bool = true) {
        let ob = other._bb
        let r = range ?? 0..<CMBlockBufferGetDataLength(ob)
        if r.isEmpty { return }
        let fl = optimizeDepth ? 0 : UInt32(kCMBlockBufferDontOptimizeDepthFlag)
        _ = CMBlockBufferAppendBufferReference(_bb, ob, r.lowerBound, r.count, fl)
    }

    public static func += (lhs: inout CMMutableDataBlockBuffer, rhs: consuming CMMutableDataBlockBuffer) {
        lhs.append(referenceOf: rhs)
    }

    public mutating func extend(by count: Int) {
        precondition(count >= 0, "CMMutableDataBlockBuffer: extend com contagem negativa")
        if count == 0 { return }
        let antes = self.count
        _ = CMBlockBufferAppendMemoryBlock(_bb, nil, count, nil, nil, 0, count, UInt32(kCMBlockBufferAssureMemoryNowFlag))
        _ = CMBlockBufferFillDataBytes(0, _bb, antes, CMBlockBufferGetDataLength(_bb) - antes)
    }

    /// troca a faixa pelos bytes; com tamanhos diferentes o bloco é remontado (prefixo + bytes + sufixo)
    public mutating func replaceSubrange(_ range: Range<Int>, with bytes: UnsafeRawBufferPointer) {
        let n = count
        precondition(range.lowerBound >= 0 && range.upperBound <= n, "CMMutableDataBlockBuffer: faixa fora")
        if range.count == bytes.count {
            if !bytes.isEmpty { _ = CMBlockBufferReplaceDataBytes(bytes.baseAddress!, _bb, range.lowerBound, bytes.count) }
            return
        }
        let novoN = n - range.count + bytes.count
        let novo = CMMutableDataBlockBuffer._novo(novoN, nil)
        if range.lowerBound > 0, let p = _cmPonteiro(_bb, 0, range.lowerBound) {
            _ = CMBlockBufferReplaceDataBytes(p, novo, 0, range.lowerBound)
        }
        if !bytes.isEmpty { _ = CMBlockBufferReplaceDataBytes(bytes.baseAddress!, novo, range.lowerBound, bytes.count) }
        let resto = n - range.upperBound
        if resto > 0, let p = _cmPonteiro(_bb, range.upperBound, resto) {
            _ = CMBlockBufferReplaceDataBytes(p, novo, range.lowerBound + bytes.count, resto)
        }
        _bb = novo
    }

    public mutating func replaceAll(with bytes: UnsafeRawBufferPointer) {
        replaceSubrange(0..<count, with: bytes)
    }

    public mutating func replaceSubrange(_ range: Range<Int>, repeating byte: UInt8) {
        precondition(range.lowerBound >= 0 && range.upperBound <= count, "CMMutableDataBlockBuffer: faixa fora")
        if range.isEmpty { return }
        _ = CMBlockBufferFillDataBytes(CChar(bitPattern: byte), _bb, range.lowerBound, range.count)
    }

    public mutating func replaceAll(repeating byte: UInt8) {
        replaceSubrange(0..<count, repeating: byte)
    }
}

extension CMMutableDataBlockBuffer {
    public typealias Index = Int
    public typealias Indices = Range<Int>

    public var startIndex: Int { 0 }
    public var endIndex: Int { count }
    public var indices: CMMutableDataBlockBuffer.Indices { 0..<count }

    public subscript(position: Int) -> UInt8 {
        get {
            precondition(position >= 0 && position < count, "CMMutableDataBlockBuffer: índice fora dos limites")
            return _cmByte(_bb, position)
        }
        set {
            precondition(position >= 0 && position < count, "CMMutableDataBlockBuffer: índice fora dos limites")
            var b = newValue
            _ = CMBlockBufferReplaceDataBytes(&b, _bb, position, 1)
        }
    }

    public struct BlockRegion: RandomAccessCollection, @unchecked Sendable {
        public typealias Index = CMMutableDataBlockBuffer.Index
        public typealias Indices = CMMutableDataBlockBuffer.Indices
        public typealias Regions = CollectionOfOne<CMMutableDataBlockBuffer.BlockRegion>
        public typealias Element = UInt8
        public typealias Iterator = IndexingIterator<CMMutableDataBlockBuffer.BlockRegion>
        public typealias SubSequence = Swift.Slice<CMMutableDataBlockBuffer.BlockRegion>

        internal let _bb: CMBlockBuffer
        public let startIndex: Int
        internal let _fim: Int

        internal init(_bb: CMBlockBuffer, startIndex: Int, _fim: Int) {
            self._bb = _bb
            self.startIndex = startIndex
            self._fim = _fim
        }

        public var endIndex: Int { _fim }
        public var count: Int { _fim - startIndex }

        public subscript(position: CMMutableDataBlockBuffer.BlockRegion.Index) -> UInt8 {
            get {
                precondition(position >= startIndex && position < _fim, "BlockRegion: índice fora dos limites")
                return _cmByte(_bb, position)
            }
            set {
                precondition(position >= startIndex && position < _fim, "BlockRegion: índice fora dos limites")
                var b = newValue
                _ = CMBlockBufferReplaceDataBytes(&b, _bb, position, 1)
            }
        }

        public var regions: CollectionOfOne<CMMutableDataBlockBuffer.BlockRegion> { CollectionOfOne(self) }

        public func withUnsafeBytes<ResultType>(_ body: (UnsafeRawBufferPointer) throws -> ResultType) rethrows
            -> ResultType {
            try body(UnsafeRawBufferPointer(start: _cmPonteiro(_bb, startIndex, count), count: count))
        }

        public func withUnsafeMutableBytes<ResultType>(_ body: (UnsafeMutableRawBufferPointer) throws -> ResultType)
            rethrows -> ResultType {
            try body(UnsafeMutableRawBufferPointer(start: _cmPonteiro(_bb, startIndex, count), count: count))
        }
    }
}

// ---------------------------------------------------------------- MemoryPool

extension CMMutableDataBlockBuffer {
    /// o pool do macOS reaproveita blocos soltos por `ageOutDuration` segundos; o CMMemoryPool do libSystem não
    /// guarda blocos (openbot_cm.c), então cada pedido é um bloco novo e flush() não tem o que soltar
    public final class MemoryPool: @unchecked Sendable {
        internal let _pool: UnsafeMutableRawPointer?
        internal let _idade: Double

        public init(ageOutDuration: Double = 0.5) {
            _idade = ageOutDuration
            _pool = CMMemoryPoolCreate(nil)
        }

        deinit {
            if let p = _pool { CMMemoryPoolInvalidate(p) }
        }

        public final func makeBlockBuffer(count: Int) -> CMMutableDataBlockBuffer {
            CMMutableDataBlockBuffer(count: count)
        }

        public final func makeBlockBuffer(copying audioBuffers: UnsafePointer<AudioBufferList>)
            -> CMMutableDataBlockBuffer {
            CMMutableDataBlockBuffer(copying: audioBuffers)
        }

        public final func flush() {
            if let p = _pool { CMMemoryPoolFlush(p) }
        }
    }
}
