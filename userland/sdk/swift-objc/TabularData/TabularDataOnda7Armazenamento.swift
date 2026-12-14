// mOS — overlay Swift do TabularData (no macOS ele é um framework só Swift:
// /System/Library/Frameworks/TabularData.framework/Versions/A/TabularData; tools/build-swift-overlays-sdk.sh).
// Assinaturas do TabularData.swiftinterface do SDK, para os nomes mangled saírem iguais; o código é do mOS.
//
// Este arquivo: o armazenamento das colunas. Uma coluna guarda os elementos num único bloco de memória: um cabeçalho
// (capacidade, quantidade e quantos nil), um mapa de bits (bit 1 = há valor na posição) e os elementos, sem o
// Optional de cada um. PackedOptionalsBuffer é a vista sem dono desse bloco; PackedOptionalsStorage é a classe dona
// dele, que a Column usa para ter cópia na escrita. Os nomes, os tipos e os membros @usableFromInline seguem o
// .swiftinterface, porque o código inlinable dos apps os chama pelos nomes mangled.
import Foundation

// MARK: - Alignment

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
@usableFromInline
internal struct Alignment {
    /// alinhamento de cada parte do bloco (cabeçalho, mapa de bits e elementos): cobre todo tipo escalar e SIMD de 16
    @usableFromInline
    internal static let bufferAlignment: Int = 16

    /// arredonda para cima até um múltiplo de bufferAlignment (nunca menos que um bloco)
    @usableFromInline
    internal static func roundToAligment(_ size: Int) -> Int {
        let a = bufferAlignment
        let blocks = (size + a - 1) / a
        return a * Swift.max(1, blocks)
    }
}

// MARK: - PackedOptionalsBuffer

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
@usableFromInline
internal struct PackedOptionalsBuffer<Element> {
    @usableFromInline
    internal let rawBuffer: UnsafeMutableRawBufferPointer

    @usableFromInline
    internal static var headerSize: Int {
        Alignment.roundToAligment(MemoryLayout<Header>.stride)
    }

    @usableFromInline
    internal static func nilBitmapSize(capacity: Int) -> Int {
        Alignment.roundToAligment((capacity + 7) / 8)
    }

    @usableFromInline
    internal var nilBitmapSize: Int {
        Self.nilBitmapSize(capacity: capacity)
    }

    @usableFromInline
    internal var headerAddress: UnsafeMutablePointer<Header> {
        rawBuffer.baseAddress!.assumingMemoryBound(to: Header.self)
    }

    @usableFromInline
    internal var nilBitmapBuffer: UnsafeMutableBufferPointer<UInt8> {
        let p = (rawBuffer.baseAddress! + Self.headerSize).assumingMemoryBound(to: UInt8.self)
        return UnsafeMutableBufferPointer(start: p, count: nilBitmapSize)
    }

    @usableFromInline
    internal var firstElementAddress: UnsafeMutablePointer<Element> {
        (rawBuffer.baseAddress! + Self.headerSize + nilBitmapSize).assumingMemoryBound(to: Element.self)
    }

    @usableFromInline
    internal var elementsBuffer: UnsafeMutableBufferPointer<Element> {
        UnsafeMutableBufferPointer(start: firstElementAddress, count: capacity)
    }

    @usableFromInline
    internal var capacity: Int {
        headerAddress.pointee.capacity
    }

    @usableFromInline
    internal var count: Int {
        get { headerAddress.pointee.count }
        nonmutating set { headerAddress.pointee.count = newValue }
    }

    @usableFromInline
    internal var nilCount: Int {
        get { headerAddress.pointee.nilCount }
        nonmutating set { headerAddress.pointee.nilCount = newValue }
    }

    @usableFromInline
    internal init(rawBuffer: UnsafeMutableRawBufferPointer) {
        self.rawBuffer = rawBuffer
    }

    /// tamanho total do bloco para uma capacidade
    internal static func _byteCount(capacity: Int) -> Int {
        headerSize + nilBitmapSize(capacity: capacity) + MemoryLayout<Element>.stride * capacity
    }

    /// reserva um bloco vazio: cabeçalho zerado com a capacidade e o mapa de bits todo em 0 (tudo nil)
    @usableFromInline
    internal static func allocate(capacity: Int) -> PackedOptionalsBuffer<Element> {
        let cap = Swift.max(0, capacity)
        let raw = UnsafeMutableRawBufferPointer.allocate(byteCount: _byteCount(capacity: cap),
                                                         alignment: Alignment.bufferAlignment)
        raw.baseAddress!.bindMemory(to: Header.self, capacity: 1).initialize(to: Header(capacity: cap))
        let bits = nilBitmapSize(capacity: cap)
        (raw.baseAddress! + headerSize).bindMemory(to: UInt8.self, capacity: bits).initialize(repeating: 0, count: bits)
        (raw.baseAddress! + headerSize + bits).bindMemory(to: Element.self, capacity: cap)
        return PackedOptionalsBuffer<Element>(rawBuffer: raw)
    }

    /// cópia de outro bloco numa capacidade maior ou igual (os elementos são copiados, o outro fica intacto)
    @usableFromInline
    internal init(copying other: PackedOptionalsBuffer<Element>, capacity: Int) {
        precondition(capacity >= other.capacity, "PackedOptionalsBuffer: capacidade menor que a do original")
        self = PackedOptionalsBuffer<Element>.allocate(capacity: capacity)
        headerAddress.pointee.count = other.count
        headerAddress.pointee.nilCount = other.nilCount
        let dstBits = nilBitmapBuffer
        let srcBits = other.nilBitmapBuffer
        for i in 0..<srcBits.count { dstBits[i] = srcBits[i] }
        let dst = firstElementAddress
        let src = other.firstElementAddress
        for i in 0..<other.count where !other.isNil(at: i) {
            (dst + i).initialize(to: src[i])
        }
    }

    /// move os elementos de outro bloco para um novo, maior ou igual; o outro fica só com nil (pronto para liberar)
    @usableFromInline
    internal init(moving other: PackedOptionalsBuffer<Element>, capacity: Int) {
        precondition(capacity >= other.capacity, "PackedOptionalsBuffer: capacidade menor que a do original")
        self = PackedOptionalsBuffer<Element>.allocate(capacity: capacity)
        let n = other.count
        headerAddress.pointee.count = n
        headerAddress.pointee.nilCount = other.nilCount
        let dstBits = nilBitmapBuffer
        let srcBits = other.nilBitmapBuffer
        for i in 0..<srcBits.count { dstBits[i] = srcBits[i] }
        let dst = firstElementAddress
        let src = other.firstElementAddress
        for i in 0..<n where !other.isNil(at: i) {
            (dst + i).moveInitialize(from: src + i, count: 1)
        }
        for i in 0..<srcBits.count { srcBits[i] = 0 }
        other.nilCount = n
    }

    /// destrói os elementos presentes e libera o bloco
    @usableFromInline
    internal func deallocate() {
        let elems = firstElementAddress
        for i in 0..<count where !isNil(at: i) {
            (elems + i).deinitialize(count: 1)
        }
        nilBitmapBuffer.baseAddress!.deinitialize(count: nilBitmapSize)
        headerAddress.deinitialize(count: 1)
        rawBuffer.deallocate()
    }

    @usableFromInline
    internal func isNil(at index: Int) -> Bool {
        let byte = nilBitmapBuffer[index >> 3]
        return byte & (UInt8(1) << UInt8(index & 7)) == 0
    }

    @usableFromInline
    internal func setNil(at index: Int) {
        nilBitmapBuffer[index >> 3] &= ~(UInt8(1) << UInt8(index & 7))
    }

    @usableFromInline
    internal func setNonNil(at index: Int) {
        nilBitmapBuffer[index >> 3] |= (UInt8(1) << UInt8(index & 7))
    }

    /// muda a quantidade em `change`: crescer acrescenta posições nil; encolher destrói o que sai do fim
    @usableFromInline
    internal func resize(by change: Int) {
        let n = count
        precondition(n + change >= 0 && n + change <= capacity, "PackedOptionalsBuffer: tamanho fora da capacidade")
        if change < 0 {
            let elems = firstElementAddress
            var i = n + change
            while i < n {
                if isNil(at: i) {
                    headerAddress.pointee.nilCount -= 1
                } else {
                    (elems + i).deinitialize(count: 1)
                    setNil(at: i)
                }
                i += 1
            }
        } else {
            headerAddress.pointee.nilCount += change
        }
        headerAddress.pointee.count = n + change
    }

    /// apaga o valor de uma posição (ela passa a nil)
    @usableFromInline
    internal func clear(at index: Int) {
        if isNil(at: index) { return }
        (firstElementAddress + index).deinitialize(count: 1)
        setNil(at: index)
        nilCount += 1
    }

    /// acrescenta no fim (a capacidade tem de bastar)
    @usableFromInline
    internal func append(_ newElement: Element?) {
        let n = count
        precondition(n < capacity, "PackedOptionalsBuffer: sem capacidade para acrescentar")
        if let v = newElement {
            (firstElementAddress + n).initialize(to: v)
            setNonNil(at: n)
        } else {
            nilCount += 1
        }
        count = n + 1
    }

    @usableFromInline
    internal func swapAt(_ i: Int, _ j: Int) {
        if i == j { return }
        let elems = firstElementAddress
        let ni = isNil(at: i)
        let nj = isNil(at: j)
        if ni && nj { return }
        if ni {
            (elems + i).moveInitialize(from: elems + j, count: 1)
            setNonNil(at: i)
            setNil(at: j)
        } else if nj {
            (elems + j).moveInitialize(from: elems + i, count: 1)
            setNonNil(at: j)
            setNil(at: i)
        } else {
            let t = (elems + i).move()
            (elems + i).moveInitialize(from: elems + j, count: 1)
            (elems + j).initialize(to: t)
        }
    }

    /// move o valor de i para j; i passa a nil (a contagem de nil segue o que sumiu de j)
    @usableFromInline
    internal func move(from i: Int, to j: Int) {
        if i == j { return }
        let elems = firstElementAddress
        let ni = isNil(at: i)
        let nj = isNil(at: j)
        if ni && nj { return }
        if ni {
            (elems + j).deinitialize(count: 1)
            setNil(at: j)
            nilCount += 1
        } else if nj {
            (elems + j).moveInitialize(from: elems + i, count: 1)
            setNil(at: i)
            setNonNil(at: j)
        } else {
            (elems + j).deinitialize(count: 1)
            (elems + j).moveInitialize(from: elems + i, count: 1)
            setNil(at: i)
            nilCount += 1
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension PackedOptionalsBuffer: MutableCollection, RandomAccessCollection {
    @usableFromInline
    internal typealias Index = Int
    @usableFromInline
    internal typealias Indices = Range<Int>
    @usableFromInline
    internal typealias Iterator = IndexingIterator<PackedOptionalsBuffer<Element>>
    @usableFromInline
    internal typealias SubSequence = Slice<PackedOptionalsBuffer<Element>>

    @usableFromInline
    internal var startIndex: Int { 0 }
    @usableFromInline
    internal var endIndex: Int { count }
    @usableFromInline
    internal func index(after i: Int) -> Int { i + 1 }
    @usableFromInline
    internal func index(before i: Int) -> Int { i - 1 }
    @usableFromInline
    internal func distance(from start: Int, to end: Int) -> Int { end - start }
    @usableFromInline
    internal var isEmpty: Bool { count == 0 }
    @usableFromInline
    internal var underestimatedCount: Int { count }

    @usableFromInline
    internal subscript(position: Int) -> Element? {
        get { isNil(at: position) ? nil : firstElementAddress[position] }
        nonmutating set {
            guard let v = newValue else {
                clear(at: position)
                return
            }
            if isNil(at: position) {
                (firstElementAddress + position).initialize(to: v)
                setNonNil(at: position)
                nilCount -= 1
            } else {
                firstElementAddress[position] = v
            }
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension PackedOptionalsBuffer: RangeReplaceableCollection {
    /// bloco de capacidade 0
    @usableFromInline
    internal init() {
        self = PackedOptionalsBuffer<Element>.allocate(capacity: 0)
    }

    @usableFromInline
    internal func replaceSubrange<C>(_ subrange: Range<Int>, with newValues: C)
        where C: Collection, C.Element == Element? {
        replaceSubrange(subrange, with: newValues.count, elementsOf: newValues)
    }

    /// troca as posições de `subrange` por `newCount` valores de `newValues`, no lugar (a capacidade tem de bastar
    /// para o crescimento: quem chama, a PackedOptionalsStorage, cresce o bloco antes)
    @usableFromInline
    internal func replaceSubrange<C>(_ subrange: Range<Int>, with newCount: Int, elementsOf newValues: C)
        where C: Collection, C.Element == Element? {
        let oldCount = count
        let growth = newCount - subrange.count
        let tailStart = subrange.upperBound
        if growth > 0 {
            resize(by: growth)
            // empurra a cauda para o fim, de trás para a frente
            var i = oldCount - 1
            while i >= tailStart {
                swapAt(i, i + growth)
                i -= 1
            }
        } else if growth < 0 {
            // puxa a cauda para trás e corta o fim
            let shrink = -growth
            var i = tailStart
            while i < oldCount {
                clear(at: i - shrink)
                move(from: i, to: i - shrink)
                i += 1
            }
            resize(by: growth)
        }
        var j = subrange.lowerBound
        var k = newValues.startIndex
        var written = 0
        while written < newCount && k != newValues.endIndex {
            self[j] = newValues[k]
            j += 1
            written += 1
            newValues.formIndex(after: &k)
        }
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension PackedOptionalsBuffer: CustomReflectable {
    @usableFromInline
    internal var customMirror: Mirror {
        Mirror(self, unlabeledChildren: Array(self), displayStyle: .collection)
    }
}

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
extension PackedOptionalsBuffer {
    @usableFromInline
    internal struct Header {
        @usableFromInline
        internal var capacity: Int
        @usableFromInline
        internal var count: Int
        @usableFromInline
        internal var nilCount: Int

        @usableFromInline
        internal init(capacity: Int, count: Int = 0, nilCount: Int = 0) {
            self.capacity = capacity
            self.count = count
            self.nilCount = nilCount
        }
    }
}

// MARK: - PackedOptionalsStorage

@available(macOS 12, iOS 15, tvOS 15, watchOS 8, *)
@usableFromInline
final internal class PackedOptionalsStorage<Element> {
    @usableFromInline
    final internal var buffer: PackedOptionalsBuffer<Element>

    @usableFromInline
    final internal var capacity: Int { buffer.capacity }
    @usableFromInline
    final internal var count: Int { buffer.count }
    @usableFromInline
    final internal var nilCount: Int { buffer.nilCount }

    @usableFromInline
    internal init(capacity: Int) {
        buffer = PackedOptionalsBuffer<Element>.allocate(capacity: capacity)
    }

    @usableFromInline
    internal init(copying other: PackedOptionalsStorage<Element>, capacity: Int) {
        buffer = PackedOptionalsBuffer<Element>(copying: other.buffer, capacity: Swift.max(capacity, other.capacity))
    }

    deinit {
        buffer.deallocate()
    }

    /// cresce no lugar (move os elementos para um bloco maior)
    @usableFromInline
    final internal func grow(minimumCapacity: Int, growForAppend: Bool) {
        let newCapacity = growCapacity(minimumCapacity: minimumCapacity, growForAppend: growForAppend)
        if newCapacity <= buffer.capacity { return }
        let novo = PackedOptionalsBuffer<Element>(moving: buffer, capacity: newCapacity)
        buffer.deallocate()
        buffer = novo
    }

    /// cópia com capacidade nova (para a cópia na escrita de uma coluna compartilhada)
    @usableFromInline
    final internal func createNew(minimumCapacity: Int, growForAppend: Bool) -> PackedOptionalsStorage<Element> {
        let newCapacity = growCapacity(minimumCapacity: minimumCapacity, growForAppend: growForAppend)
        return PackedOptionalsStorage(copying: self, capacity: Swift.max(newCapacity, count))
    }

    /// a capacidade a usar: no acréscimo dobra (crescimento geométrico), senão o mínimo pedido
    @usableFromInline
    final internal func growCapacity(minimumCapacity: Int, growForAppend: Bool) -> Int {
        let atual = buffer.capacity
        if minimumCapacity <= atual { return atual }
        if growForAppend { return Swift.max(minimumCapacity, atual * 2, 8) }
        return minimumCapacity
    }

    @usableFromInline
    final internal func resize(by change: Int) {
        buffer.resize(by: change)
    }

    @usableFromInline
    final internal func append(_ element: Element?) {
        buffer.append(element)
    }
}
