// mOS — overlay Swift do CoreMIDI: as visões de MIDIPacket/MIDIPacketList (MIDI 1.0, bytes) e de
// MIDIEventPacket/MIDIEventList (UMP, palavras de 32 bits) que o .swiftinterface do SDK declara: sequências e coleções
// sobre os bytes/palavras de um pacote, iteração pelos pacotes de uma lista, os ponteiros mutáveis e os Builders que
// montam pacotes e listas na memória com o layout do MIDIServices.h (pack 4). A montagem das listas usa as funções C
// do libSystem (MIDIPacketListInit/Add e MIDIEventListInit/Add, em coremidi.c), como no macOS.

// ---------------------------------------------------------------- deslocamentos e avanço (MIDIPacketNext do SDK)

@inline(__always) internal func _mosPacoteDados(_ p: UnsafePointer<MIDIPacket>) -> UnsafePointer<UInt8> {
    return (UnsafeRawPointer(p) + MemoryLayout<MIDIPacket>.offset(of: \MIDIPacket.data)!).assumingMemoryBound(to: UInt8.self)
}
@inline(__always) internal func _mosPacoteDadosM(_ p: UnsafeMutablePointer<MIDIPacket>) -> UnsafeMutablePointer<UInt8> {
    return (UnsafeMutableRawPointer(p) + MemoryLayout<MIDIPacket>.offset(of: \MIDIPacket.data)!).assumingMemoryBound(to: UInt8.self)
}
@inline(__always) internal func _mosEventoPalavras(_ p: UnsafePointer<MIDIEventPacket>) -> UnsafePointer<UInt32> {
    return (UnsafeRawPointer(p) + MemoryLayout<MIDIEventPacket>.offset(of: \MIDIEventPacket.words)!).assumingMemoryBound(to: UInt32.self)
}
@inline(__always) internal func _mosEventoPalavrasM(_ p: UnsafeMutablePointer<MIDIEventPacket>) -> UnsafeMutablePointer<UInt32> {
    return (UnsafeMutableRawPointer(p) + MemoryLayout<MIDIEventPacket>.offset(of: \MIDIEventPacket.words)!).assumingMemoryBound(to: UInt32.self)
}
/// O pacote seguinte numa MIDIPacketList: logo depois dos dados; no ARM, alinhado em 4 bytes (MIDIPacketNext).
internal func _mosPacoteSeguinte(_ p: UnsafePointer<MIDIPacket>) -> UnsafePointer<MIDIPacket> {
    var fim = UInt(bitPattern: _mosPacoteDados(p) + Int(p.pointee.length))
    #if arch(arm64) || arch(arm)
    fim = (fim + 3) & ~3
    #endif
    return UnsafePointer<MIDIPacket>(bitPattern: fim)!
}
/// O pacote seguinte numa MIDIEventList: logo depois das palavras (MIDIEventPacketNext).
internal func _mosEventoSeguinte(_ p: UnsafePointer<MIDIEventPacket>) -> UnsafePointer<MIDIEventPacket> {
    return UnsafeRawPointer(_mosEventoPalavras(p) + Int(p.pointee.wordCount)).assumingMemoryBound(to: MIDIEventPacket.self)
}
internal func _mosPrimeiroPacote(_ l: UnsafePointer<MIDIPacketList>) -> UnsafePointer<MIDIPacket> {
    return (UnsafeRawPointer(l) + MemoryLayout<MIDIPacketList>.offset(of: \MIDIPacketList.packet)!).assumingMemoryBound(to: MIDIPacket.self)
}
internal func _mosPrimeiroEvento(_ l: UnsafePointer<MIDIEventList>) -> UnsafePointer<MIDIEventPacket> {
    return (UnsafeRawPointer(l) + MemoryLayout<MIDIEventList>.offset(of: \MIDIEventList.packet)!).assumingMemoryBound(to: MIDIEventPacket.self)
}
/// Tamanho do cabeçalho de um MIDIPacket (timeStamp + length) e de um MIDIEventPacket (timeStamp + wordCount).
internal let _mosCabecalhoPacote = MemoryLayout<MIDIPacket>.offset(of: \MIDIPacket.data)!
internal let _mosCabecalhoEvento = MemoryLayout<MIDIEventPacket>.offset(of: \MIDIEventPacket.words)!

// ---------------------------------------------------------------- MIDIPacket: bytes

@available(macOS 10.15, iOS 13.0, *)
public struct UnsafeMutableMIDIPacketPointer {
    internal let _p: UnsafeMutablePointer<MIDIPacket>
    public init(_ p: UnsafeMutablePointer<MIDIPacket>) { _p = p }
    public init?(_ p: UnsafeMutablePointer<MIDIPacket>?) {
        guard let p = p else { return nil }
        _p = p
    }
    /// Quantos bytes o pacote tem (o campo length).
    public var count: Int {
        get { return Int(_p.pointee.length) }
        nonmutating set(newValue) { _p.pointee.length = UInt16(truncatingIfNeeded: newValue) }
    }
    public var timeStamp: Int {
        get { return Int(truncatingIfNeeded: _p.pointee.timeStamp) }
        nonmutating set(newValue) { _p.pointee.timeStamp = MIDITimeStamp(truncatingIfNeeded: newValue) }
    }
}

@available(macOS 10.15, iOS 13.0, *)
extension UnsafeMutableMIDIPacketPointer: MutableCollection, RandomAccessCollection {
    public typealias Element = UInt8
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public var startIndex: Int { return 0 }
    public var endIndex: Int { return count }
    public subscript(index: Index) -> Element {
        get {
            precondition(index >= 0 && index < count, "índice fora do pacote MIDI")
            return _mosPacoteDadosM(_p)[index]
        }
        nonmutating set(newValue) {
            precondition(index >= 0 && index < count, "índice fora do pacote MIDI")
            _mosPacoteDadosM(_p)[index] = newValue
        }
    }
    public typealias Iterator = MIDIPacket.ByteSequence.Iterator
    public typealias SubSequence = Slice<UnsafeMutableMIDIPacketPointer>
}

@available(macOS 10.15, iOS 13.0, *)
extension UnsafeMutableMIDIPacketPointer: Sequence {
    public func makeIterator() -> MIDIPacket.ByteSequence.Iterator {
        return MIDIPacket.ByteSequence.Iterator(MIDIPacket.ByteSequence(_p: UnsafePointer(_p)))
    }
}

extension MIDIPacket {
    @available(macOS 10.15, iOS 13.0, *)
    public struct ByteSequence: Sequence {
        internal let _p: UnsafePointer<MIDIPacket>
        internal init(_p: UnsafePointer<MIDIPacket>) { self._p = _p }
        public func makeIterator() -> Iterator { return Iterator(self) }
        public var count: Int { return Int(_p.pointee.length) }
        public struct Iterator: IteratorProtocol {
            internal let _dados: UnsafePointer<UInt8>
            internal let _n: Int
            internal var _i = 0
            public init(_ s: ByteSequence) {
                _dados = _mosPacoteDados(s._p)
                _n = s.count
            }
            public mutating func next() -> UInt8? {
                guard _i < _n else { return nil }
                defer { _i += 1 }
                return _dados[_i]
            }
            public typealias Element = UInt8
        }
        public typealias Element = UInt8
    }

    @available(macOS 10.15, iOS 13.0, *)
    public struct ByteCollection: RandomAccessCollection {
        public typealias Element = UInt8
        public typealias Index = Int
        public typealias Indices = Range<Int>
        internal let _p: UnsafePointer<MIDIPacket>
        public init(_ p: UnsafePointer<MIDIPacket>) { _p = p }
        public init?(_ p: UnsafePointer<MIDIPacket>?) {
            guard let p = p else { return nil }
            _p = p
        }
        public var count: Int { return Int(_p.pointee.length) }
        public var startIndex: Int { return 0 }
        public var endIndex: Int { return count }
        public subscript(index: Index) -> Element {
            precondition(index >= 0 && index < count, "índice fora do pacote MIDI")
            return _mosPacoteDados(_p)[index]
        }
        public typealias Iterator = IndexingIterator<ByteCollection>
        public typealias SubSequence = Slice<ByteCollection>
    }
}

extension UnsafePointer where Pointee == MIDIPacket {
    @available(macOS 10.15, iOS 13.0, *)
    public func sequence() -> MIDIPacket.ByteSequence { return MIDIPacket.ByteSequence(_p: self) }
    @available(macOS 10.15, iOS 13.0, *)
    public func bytes() -> MIDIPacket.ByteCollection { return MIDIPacket.ByteCollection(self) }
}

extension MIDIPacket {
    /// Monta um MIDIPacket só (cabeçalho + até `capacity` bytes) num bloco próprio.
    @available(macOS 10.15, iOS 13.0, *)
    public class Builder {
        internal let _mem: UnsafeMutableRawPointer
        internal let _capacidade: Int
        public var capacity: Int { return _capacidade }
        public init(maximumNumberMIDIBytes: Int) {
            precondition(maximumNumberMIDIBytes >= 0, "capacidade negativa")
            _capacidade = maximumNumberMIDIBytes
            // nunca menor que um MIDIPacket do header (256 bytes de dados): quem lê pelo struct não passa do fim
            let tamanho = max(_mosCabecalhoPacote + maximumNumberMIDIBytes, MemoryLayout<MIDIPacket>.size)
            _mem = UnsafeMutableRawPointer.allocate(byteCount: tamanho, alignment: 8)
            _mem.initializeMemory(as: UInt8.self, repeating: 0, count: tamanho)
        }
        deinit { _mem.deallocate() }
        internal var _pacote: UnsafeMutablePointer<MIDIPacket> { return _mem.assumingMemoryBound(to: MIDIPacket.self) }
        public var count: Int { return Int(_pacote.pointee.length) }
        public var timeStamp: Int {
            get { return Int(truncatingIfNeeded: _pacote.pointee.timeStamp) }
            set(newValue) { _pacote.pointee.timeStamp = MIDITimeStamp(truncatingIfNeeded: newValue) }
        }
        public func append(_ midiBytes: UInt8...) {
            let n = count
            precondition(n + midiBytes.count <= capacity, "MIDIPacket.Builder: mais bytes que a capacidade")
            let d = _mosPacoteDadosM(_pacote)
            for (i, b) in midiBytes.enumerated() { d[n + i] = b }
            _pacote.pointee.length = UInt16(n + midiBytes.count)
        }
        public func withUnsafePointer<Result>(_ body: (UnsafePointer<MIDIPacket>) -> Result) -> Result {
            return body(UnsafePointer(_pacote))
        }
        public func withUnsafeMutableMIDIPacketPointer<Result>(_ body: (inout UnsafeMutableMIDIPacketPointer) -> Result) -> Result {
            var p = UnsafeMutableMIDIPacketPointer(_pacote)
            return body(&p)
        }
    }
}

// ---------------------------------------------------------------- MIDIPacketList

extension UnsafePointer where Pointee == MIDIPacketList {
    @available(macOS 10.15, iOS 13.0, *)
    public func unsafeSequence() -> MIDIPacketList.UnsafeSequence { return MIDIPacketList.UnsafeSequence(_l: self) }
}

extension MIDIPacketList {
    /// Bytes ocupados pela lista: do começo até o fim do último pacote.
    @available(macOS 10.15, iOS 13.0, *)
    public static func sizeInBytes(pktList: UnsafePointer<MIDIPacketList>) -> Int {
        var p = _mosPrimeiroPacote(pktList)
        let n = Int(pktList.pointee.numPackets)
        if n == 0 { return MemoryLayout<UInt32>.size }
        for _ in 0..<(n - 1) { p = _mosPacoteSeguinte(p) }
        let fim = UnsafeRawPointer(_mosPacoteDados(p) + Int(p.pointee.length))
        return fim - UnsafeRawPointer(pktList)
    }

    @available(macOS 10.15, iOS 13.0, *)
    public struct UnsafeSequence: Sequence {
        internal let _l: UnsafePointer<MIDIPacketList>
        internal init(_l: UnsafePointer<MIDIPacketList>) { self._l = _l }
        public func makeIterator() -> Iterator { return Iterator(self) }
        public var count: Int { return Int(_l.pointee.numPackets) }
        public struct Iterator: IteratorProtocol {
            internal var _p: UnsafePointer<MIDIPacket>
            internal var _restam: Int
            public init(_ s: UnsafeSequence) {
                _p = _mosPrimeiroPacote(s._l)
                _restam = s.count
            }
            public mutating func next() -> UnsafePointer<MIDIPacket>? {
                guard _restam > 0 else { return nil }
                let atual = _p
                _restam -= 1
                if _restam > 0 { _p = _mosPacoteSeguinte(atual) }
                return atual
            }
            public typealias Element = UnsafePointer<MIDIPacket>
        }
        public typealias Element = UnsafePointer<MIDIPacket>
    }
}

/// Um MIDIPacketList de `byteSize` bytes sendo montado: o init o prepara (MIDIPacketListInit) e o append acrescenta
/// com MIDIPacketListAdd (que junta no último pacote quando o carimbo é o mesmo e nenhum dos dois é SysEx).
@available(macOS 10.15, iOS 13.0, *)
public struct UnsafeMutableMIDIPacketListPointer: Sequence {
    internal let _l: UnsafeMutablePointer<MIDIPacketList>
    internal var _cur: UnsafeMutablePointer<MIDIPacket>
    public let listSizeInBytes: Int
    public private(set) var lastPacket: UnsafeMutablePointer<MIDIPacket>?
    public init(_ p: UnsafeMutablePointer<MIDIPacketList>, byteSize: Int) {
        _l = p
        listSizeInBytes = byteSize
        _cur = MIDIPacketListInit(p)
        lastPacket = nil
    }
    public init?(_ p: UnsafeMutablePointer<MIDIPacketList>?, byteSize: Int) {
        guard let p = p else { return nil }
        self.init(p, byteSize: byteSize)
    }
    public var count: Int { return Int(_l.pointee.numPackets) }
    public mutating func clear() {
        _cur = MIDIPacketListInit(_l)
        lastPacket = nil
    }
    @discardableResult
    public mutating func append(timestamp: MIDITimeStamp, data: [UInt8]) -> UnsafePointer<MIDIPacket>? {
        let r = data.withUnsafeBufferPointer { b in
            MIDIPacketListAdd(_l, UInt(listSizeInBytes), _cur, timestamp, UInt(b.count), b.baseAddress)
        }
        guard let novo = r else { return nil }
        _cur = novo
        lastPacket = novo
        return UnsafePointer(novo)
    }
    public func makeIterator() -> MIDIPacketList.UnsafeSequence.Iterator {
        return MIDIPacketList.UnsafeSequence.Iterator(MIDIPacketList.UnsafeSequence(_l: UnsafePointer(_l)))
    }
    public typealias Element = UnsafePointer<MIDIPacket>
    public typealias Iterator = MIDIPacketList.UnsafeSequence.Iterator
}

extension MIDIPacketList {
    /// Monta uma MIDIPacketList num bloco próprio de `byteSize` bytes.
    @available(macOS 10.15, iOS 13.0, *)
    public class Builder {
        internal let _mem: UnsafeMutableRawPointer
        internal var _ptr: UnsafeMutableMIDIPacketListPointer
        public init(byteSize: Int) {
            let tamanho = max(byteSize, MemoryLayout<MIDIPacketList>.size)
            _mem = UnsafeMutableRawPointer.allocate(byteCount: tamanho, alignment: 8)
            _mem.initializeMemory(as: UInt8.self, repeating: 0, count: tamanho)
            _ptr = UnsafeMutableMIDIPacketListPointer(_mem.assumingMemoryBound(to: MIDIPacketList.self), byteSize: byteSize)
        }
        deinit { _mem.deallocate() }
        @discardableResult
        public func append(timestamp: MIDITimeStamp, data: [UInt8]) -> UnsafePointer<MIDIPacket>? {
            return _ptr.append(timestamp: timestamp, data: data)
        }
        public func clear() { _ptr.clear() }
        public var count: Int { return _ptr.count }
        public func withUnsafePointer<Result>(_ body: (UnsafePointer<MIDIPacketList>) -> Result) -> Result {
            return body(UnsafePointer(_ptr._l))
        }
        public func withUnsafeMutableMIDIPacketListPointer<Result>(_ body: (inout UnsafeMutableMIDIPacketListPointer) -> Result) -> Result {
            return body(&_ptr)
        }
    }
}

// ---------------------------------------------------------------- MIDIEventPacket: palavras UMP

@available(macOS 11.0, iOS 14.0, *)
public struct UnsafeMutableMIDIEventPacketPointer {
    internal let _p: UnsafeMutablePointer<MIDIEventPacket>
    public init(_ p: UnsafeMutablePointer<MIDIEventPacket>) { _p = p }
    public init?(_ p: UnsafeMutablePointer<MIDIEventPacket>?) {
        guard let p = p else { return nil }
        _p = p
    }
    /// Quantas palavras o pacote tem (o campo wordCount).
    public var count: Int {
        get { return Int(_p.pointee.wordCount) }
        nonmutating set(newValue) { _p.pointee.wordCount = UInt32(truncatingIfNeeded: newValue) }
    }
    public var timeStamp: Int {
        get { return Int(truncatingIfNeeded: _p.pointee.timeStamp) }
        nonmutating set(newValue) { _p.pointee.timeStamp = MIDITimeStamp(truncatingIfNeeded: newValue) }
    }
}

@available(macOS 11.0, iOS 14.0, *)
extension UnsafeMutableMIDIEventPacketPointer: MutableCollection, RandomAccessCollection {
    public typealias Element = UInt32
    public typealias Index = Int
    public typealias Indices = Range<Int>
    public var startIndex: Int { return 0 }
    public var endIndex: Int { return count }
    public subscript(index: Index) -> Element {
        get {
            precondition(index >= 0 && index < count, "índice fora do pacote UMP")
            return _mosEventoPalavrasM(_p)[index]
        }
        nonmutating set(newValue) {
            precondition(index >= 0 && index < count, "índice fora do pacote UMP")
            _mosEventoPalavrasM(_p)[index] = newValue
        }
    }
    public typealias Iterator = MIDIEventPacket.WordSequence.Iterator
    public typealias SubSequence = Slice<UnsafeMutableMIDIEventPacketPointer>
}

@available(macOS 11.0, iOS 14.0, *)
extension UnsafeMutableMIDIEventPacketPointer: Sequence {
    public func makeIterator() -> MIDIEventPacket.WordSequence.Iterator {
        return MIDIEventPacket.WordSequence.Iterator(MIDIEventPacket.WordSequence(_p: UnsafePointer(_p)))
    }
}

extension MIDIEventPacket {
    @available(macOS 11.0, iOS 14.0, *)
    public struct WordSequence: Sequence {
        internal let _p: UnsafePointer<MIDIEventPacket>
        internal init(_p: UnsafePointer<MIDIEventPacket>) { self._p = _p }
        public func makeIterator() -> Iterator { return Iterator(self) }
        public var count: Int { return Int(_p.pointee.wordCount) }
        public struct Iterator: IteratorProtocol {
            internal let _w: UnsafePointer<UInt32>
            internal let _n: Int
            internal var _i = 0
            public init(_ s: WordSequence) {
                _w = _mosEventoPalavras(s._p)
                _n = s.count
            }
            public mutating func next() -> UInt32? {
                guard _i < _n else { return nil }
                defer { _i += 1 }
                return _w[_i]
            }
            public typealias Element = UInt32
        }
        public typealias Element = UInt32
    }

    @available(macOS 11.0, iOS 14.0, *)
    public struct WordCollection: RandomAccessCollection {
        public typealias Element = UInt32
        public typealias Index = Int
        public typealias Indices = Range<Int>
        internal let _p: UnsafePointer<MIDIEventPacket>
        public init(_ p: UnsafePointer<MIDIEventPacket>) { _p = p }
        public init?(_ p: UnsafePointer<MIDIEventPacket>?) {
            guard let p = p else { return nil }
            _p = p
        }
        public var count: Int { return Int(_p.pointee.wordCount) }
        public var startIndex: Int { return 0 }
        public var endIndex: Int { return count }
        public subscript(index: Index) -> Element {
            precondition(index >= 0 && index < count, "índice fora do pacote UMP")
            return _mosEventoPalavras(_p)[index]
        }
        public typealias Iterator = IndexingIterator<WordCollection>
        public typealias SubSequence = Slice<WordCollection>
    }
}

extension UnsafePointer where Pointee == MIDIEventPacket {
    @available(macOS 11.0, iOS 14.0, *)
    public func sequence() -> MIDIEventPacket.WordSequence { return MIDIEventPacket.WordSequence(_p: self) }
    @available(macOS 11.0, iOS 14.0, *)
    public func words() -> MIDIEventPacket.WordCollection { return MIDIEventPacket.WordCollection(self) }
}

extension MIDIEventPacket {
    /// Monta um MIDIEventPacket só (até `capacity` palavras, no máximo as 64 do struct).
    @available(macOS 11.0, iOS 14.0, *)
    public class Builder {
        internal let _pacote: UnsafeMutablePointer<MIDIEventPacket>
        internal let _capacidade: Int
        public var capacity: Int { return _capacidade }
        public init(maximumNumberMIDIWords: Int) {
            precondition(maximumNumberMIDIWords >= 0 && maximumNumberMIDIWords <= 64,
                         "MIDIEventPacket.Builder: um pacote UMP tem no máximo 64 palavras")
            _capacidade = maximumNumberMIDIWords
            _pacote = UnsafeMutablePointer<MIDIEventPacket>.allocate(capacity: 1)
            UnsafeMutableRawPointer(_pacote).initializeMemory(as: UInt8.self, repeating: 0, count: MemoryLayout<MIDIEventPacket>.size)
        }
        deinit { _pacote.deallocate() }
        public var count: Int { return Int(_pacote.pointee.wordCount) }
        public var timeStamp: Int {
            get { return Int(truncatingIfNeeded: _pacote.pointee.timeStamp) }
            set(newValue) { _pacote.pointee.timeStamp = MIDITimeStamp(truncatingIfNeeded: newValue) }
        }
        public func append(_ midiWords: UInt32...) {
            let n = count
            precondition(n + midiWords.count <= capacity, "MIDIEventPacket.Builder: mais palavras que a capacidade")
            let w = _mosEventoPalavrasM(_pacote)
            for (i, x) in midiWords.enumerated() { w[n + i] = x }
            _pacote.pointee.wordCount = UInt32(n + midiWords.count)
        }
        public func withUnsafePointer<Result>(_ body: (UnsafePointer<MIDIEventPacket>) -> Result) -> Result {
            return body(UnsafePointer(_pacote))
        }
        public func withUnsafeMutableMIDIEventPacketPointer<Result>(_ body: (inout UnsafeMutableMIDIEventPacketPointer) -> Result) -> Result {
            var p = UnsafeMutableMIDIEventPacketPointer(_pacote)
            return body(&p)
        }
    }
}

// ---------------------------------------------------------------- MIDIEventList

extension UnsafePointer where Pointee == MIDIEventList {
    @available(macOS 11.0, iOS 14.0, *)
    public func unsafeSequence() -> MIDIEventList.UnsafeSequence { return MIDIEventList.UnsafeSequence(_l: self) }
}

extension MIDIEventList {
    /// Bytes ocupados pela lista: do começo até o fim do último pacote.
    @available(macOS 11.0, iOS 14.0, *)
    public static func sizeInBytes(pktList: UnsafePointer<MIDIEventList>) -> Int {
        var p = _mosPrimeiroEvento(pktList)
        for _ in 0..<Int(pktList.pointee.numPackets) { p = _mosEventoSeguinte(p) }
        return UnsafeRawPointer(p) - UnsafeRawPointer(pktList)
    }

    @available(macOS 11.0, iOS 14.0, *)
    public struct UnsafeSequence: Sequence {
        internal let _l: UnsafePointer<MIDIEventList>
        internal init(_l: UnsafePointer<MIDIEventList>) { self._l = _l }
        public func makeIterator() -> Iterator { return Iterator(self) }
        public var count: Int { return Int(_l.pointee.numPackets) }
        public struct Iterator: IteratorProtocol {
            internal var _p: UnsafePointer<MIDIEventPacket>
            internal var _restam: Int
            public init(_ s: UnsafeSequence) {
                _p = _mosPrimeiroEvento(s._l)
                _restam = s.count
            }
            public mutating func next() -> UnsafePointer<MIDIEventPacket>? {
                guard _restam > 0 else { return nil }
                let atual = _p
                _restam -= 1
                if _restam > 0 { _p = _mosEventoSeguinte(atual) }
                return atual
            }
            public typealias Element = UnsafePointer<MIDIEventPacket>
        }
        public typealias Element = UnsafePointer<MIDIEventPacket>
    }
}

/// Uma MIDIEventList de `wordSize` palavras de 32 bits. Com o protocolo, o init a prepara (MIDIEventListInit); sem
/// ele, a lista já existe e o append continua depois do último pacote dela, no protocolo que ela tem.
@available(macOS 11.0, iOS 14.0, *)
public struct UnsafeMutableMIDIEventListPointer: Sequence {
    internal let _l: UnsafeMutablePointer<MIDIEventList>
    internal var _cur: UnsafeMutablePointer<MIDIEventPacket>
    internal let _palavras: Int
    public private(set) var lastPacket: UnsafeMutablePointer<MIDIEventPacket>?
    public var listSizeInBytes: Int { return _palavras * MemoryLayout<UInt32>.size }
    public var midiProtocol: MIDIProtocolID { return _l.pointee.protocol }
    public init(_ p: UnsafeMutablePointer<MIDIEventList>, wordSize: Int, inProtocol: MIDIProtocolID) {
        _l = p
        _palavras = wordSize
        _cur = MIDIEventListInit(p, inProtocol)
        lastPacket = nil
    }
    public init?(_ p: UnsafeMutablePointer<MIDIEventList>?, wordSize: Int) {
        guard let p = p else { return nil }
        _l = p
        _palavras = wordSize
        let n = Int(p.pointee.numPackets)
        var q = _mosPrimeiroEvento(UnsafePointer(p))
        if n > 0 {
            for _ in 0..<(n - 1) { q = _mosEventoSeguinte(q) }
            lastPacket = UnsafeMutablePointer(mutating: q)
        } else {
            lastPacket = nil
        }
        _cur = UnsafeMutablePointer(mutating: q)
    }
    public var count: Int { return Int(_l.pointee.numPackets) }
    public mutating func clear() {
        _cur = MIDIEventListInit(_l, _l.pointee.protocol)
        lastPacket = nil
    }
    @discardableResult
    public mutating func append(timestamp: MIDITimeStamp, words: [UInt32]) -> UnsafePointer<MIDIEventPacket>? {
        let r = words.withUnsafeBufferPointer { b in
            MIDIEventListAdd(_l, UInt(listSizeInBytes), _cur, timestamp, UInt(b.count), b.baseAddress)
        }
        guard let novo = r else { return nil }
        _cur = novo
        lastPacket = novo
        return UnsafePointer(novo)
    }
    public func makeIterator() -> MIDIEventList.UnsafeSequence.Iterator {
        return MIDIEventList.UnsafeSequence.Iterator(MIDIEventList.UnsafeSequence(_l: UnsafePointer(_l)))
    }
    public typealias Element = UnsafePointer<MIDIEventPacket>
    public typealias Iterator = MIDIEventList.UnsafeSequence.Iterator
}

extension MIDIEventList {
    /// Monta uma MIDIEventList num bloco próprio de `wordSize` palavras.
    @available(macOS 11.0, iOS 14.0, *)
    public class Builder {
        internal let _mem: UnsafeMutableRawPointer
        internal var _ptr: UnsafeMutableMIDIEventListPointer
        public init(inProtocol: MIDIProtocolID, wordSize: Int) {
            let tamanho = max(wordSize * MemoryLayout<UInt32>.size, MemoryLayout<MIDIEventList>.size)
            _mem = UnsafeMutableRawPointer.allocate(byteCount: tamanho, alignment: 8)
            _mem.initializeMemory(as: UInt8.self, repeating: 0, count: tamanho)
            _ptr = UnsafeMutableMIDIEventListPointer(_mem.assumingMemoryBound(to: MIDIEventList.self), wordSize: wordSize,
                                                     inProtocol: inProtocol)
        }
        deinit { _mem.deallocate() }
        @discardableResult
        public func append(timestamp: MIDITimeStamp, words: [UInt32]) -> UnsafePointer<MIDIEventPacket>? {
            return _ptr.append(timestamp: timestamp, words: words)
        }
        public func clear() { _ptr.clear() }
        public var count: Int { return _ptr.count }
        public func withUnsafePointer<Result>(_ body: (UnsafePointer<MIDIEventList>) -> Result) -> Result {
            return body(UnsafePointer(_ptr._l))
        }
        public func withUnsafeMutableMIDIEventListPointer<Result>(_ body: (inout UnsafeMutableMIDIEventListPointer) -> Result) -> Result {
            return body(&_ptr)
        }
    }
}
