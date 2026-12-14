// mOS — overlay Foundation: as sequências assíncronas de texto do Foundation da Apple sobre qualquer AsyncSequence de
// bytes (URL.AsyncBytes, FileHandle.AsyncBytes, URLSession.AsyncBytes...): unicodeScalars, characters e lines.
// Os iteradores @frozen têm os mesmos campos @usableFromInline do SDK (o código inlinable dos apps os acessa direto);
// os corpos são do mOS.

import _Concurrency

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
public struct AsyncUnicodeScalarSequence<Base: AsyncSequence>: AsyncSequence where Base.Element == UInt8 {
    public typealias Element = UnicodeScalar

    @usableFromInline internal var base: Base

    @frozen
    public struct AsyncIterator: AsyncIteratorProtocol {
        public typealias Element = UnicodeScalar

        @usableFromInline internal var _base: Base.AsyncIterator
        /// um byte lido além do fim de uma sequência UTF-8 incompleta, guardado para a próxima chamada
        @usableFromInline internal var _leftover: UInt8? = nil

        @usableFromInline internal init(_base: Base.AsyncIterator) { self._base = _base }

        /// quantos bytes de continuação seguem um byte inicial; nil se o byte não pode abrir uma sequência
        @inlinable @inline(__always)
        internal func _expectedContinuationCountForByte(_ byte: UInt8) -> Int? {
            switch byte {
            case 0x00...0x7F: return 0
            case 0xC0...0xDF: return 1
            case 0xE0...0xEF: return 2
            case 0xF0...0xF7: return 3
            default: return nil   // continuação solta ou byte inválido
            }
        }

        @inlinable
        internal mutating func _nextComplexScalar(_ first: UInt8) async rethrows -> UnicodeScalar? {
            guard let need = _expectedContinuationCountForByte(first) else { return "\u{FFFD}" }
            var value = need == 1 ? UInt32(first & 0x1F) : need == 2 ? UInt32(first & 0x0F) : UInt32(first & 0x07)
            var got = 0
            while got < need {
                guard let b = try await _base.next() else { return "\u{FFFD}" }
                if b & 0xC0 != 0x80 {
                    // sequência cortada: o byte novo começa outra
                    _leftover = b
                    return "\u{FFFD}"
                }
                value = (value << 6) | UInt32(b & 0x3F)
                got += 1
            }
            return UnicodeScalar(value) ?? "\u{FFFD}"
        }

        @inlinable @inline(__always)
        public mutating func next() async rethrows -> UnicodeScalar? {
            let byte: UInt8
            if let l = _leftover {
                _leftover = nil
                byte = l
            } else {
                guard let b = try await _base.next() else { return nil }
                byte = b
            }
            if byte < 0x80 { return UnicodeScalar(byte) }
            return try await _nextComplexScalar(byte)
        }

        @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
        @_implements(_Concurrency.AsyncIteratorProtocol, Failure)
        public typealias __AsyncIteratorProtocol_Failure = Base.Failure
    }

    public func makeAsyncIterator() -> AsyncIterator { AsyncIterator(_base: base.makeAsyncIterator()) }

    @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    @_implements(_Concurrency.AsyncSequence, Failure)
    public typealias __AsyncSequence_Failure = Base.Failure
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension AsyncUnicodeScalarSequence: Sendable where Base: Sendable {}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension AsyncUnicodeScalarSequence.AsyncIterator: Sendable where Base.AsyncIterator: Sendable {}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
public struct AsyncCharacterSequence<Base: AsyncSequence>: AsyncSequence where Base.Element == UInt8 {
    public typealias Element = Character

    @usableFromInline internal var underlying: AsyncUnicodeScalarSequence<Base>

    @frozen
    public struct AsyncIterator: AsyncIteratorProtocol {
        public typealias Element = Character

        @usableFromInline internal var remaining: AsyncUnicodeScalarSequence<Base>.AsyncIterator
        /// os escalares lidos e ainda não entregues; um caractere só sai quando o seguinte começa outro
        @usableFromInline internal var accumulator: String = ""

        @usableFromInline internal init(remaining: AsyncUnicodeScalarSequence<Base>.AsyncIterator) { self.remaining = remaining }

        @inlinable @inline(__always)
        public mutating func next() async rethrows -> Character? {
            while let s = try await remaining.next() {
                accumulator.unicodeScalars.append(s)
                // com dois caracteres no acumulador, o primeiro está completo
                if accumulator.count >= 2 { return accumulator.removeFirst() }
            }
            return accumulator.isEmpty ? nil : accumulator.removeFirst()
        }

        @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
        @_implements(_Concurrency.AsyncIteratorProtocol, Failure)
        public typealias __AsyncIteratorProtocol_Failure = Base.Failure
    }

    public func makeAsyncIterator() -> AsyncIterator { AsyncIterator(remaining: underlying.makeAsyncIterator()) }

    @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    @_implements(_Concurrency.AsyncSequence, Failure)
    public typealias __AsyncSequence_Failure = Base.Failure
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension AsyncCharacterSequence: Sendable where Base: Sendable {}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension AsyncCharacterSequence.AsyncIterator: Sendable where Base.AsyncIterator: Sendable {}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
public struct AsyncLineSequence<Base: AsyncSequence>: AsyncSequence where Base.Element == UInt8 {
    public typealias Element = String

    internal var base: Base

    public struct AsyncIterator: AsyncIteratorProtocol {
        public typealias Element = String

        internal var _base: Base.AsyncIterator
        internal var _buffer: [UInt8] = []
        internal var _peek: UInt8? = nil

        internal init(_base: Base.AsyncIterator) { self._base = _base }

        internal mutating func _nextByte() async rethrows -> UInt8? {
            if let p = _peek { _peek = nil; return p }
            return try await _base.next()
        }

        internal mutating func _yield() -> String {
            let s = String(decoding: _buffer, as: UTF8.self)
            _buffer.removeAll(keepingCapacity: true)
            return s
        }

        /// a próxima linha, sem o terminador. Como no macOS, terminam linha: LF, CR, CR LF, NEL (U+0085),
        /// LS (U+2028) e PS (U+2029); uma linha vazia no fim do arquivo não é entregue
        public mutating func next() async rethrows -> String? {
            while let b = try await _nextByte() {
                switch b {
                case 0x0A:
                    return _yield()
                case 0x0D:
                    let n = try await _nextByte()
                    if let n, n != 0x0A { _peek = n }
                    return _yield()
                case 0x85 where _buffer.last == 0xC2:
                    _buffer.removeLast()
                    return _yield()
                case 0xA8, 0xA9:
                    if _buffer.count >= 2, _buffer[_buffer.count - 2] == 0xE2, _buffer[_buffer.count - 1] == 0x80 {
                        _buffer.removeLast(2)
                        return _yield()
                    }
                    _buffer.append(b)
                default:
                    _buffer.append(b)
                }
            }
            return _buffer.isEmpty ? nil : _yield()
        }

        @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
        @_implements(_Concurrency.AsyncIteratorProtocol, Failure)
        public typealias __AsyncIteratorProtocol_Failure = Base.Failure
    }

    public func makeAsyncIterator() -> AsyncIterator { AsyncIterator(_base: base.makeAsyncIterator()) }

    @available(macOS 15.0, iOS 18.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    @_implements(_Concurrency.AsyncSequence, Failure)
    public typealias __AsyncSequence_Failure = Base.Failure
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension AsyncLineSequence: Sendable where Base: Sendable {}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension AsyncLineSequence.AsyncIterator: Sendable where Base.AsyncIterator: Sendable {}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension AsyncSequence where Self.Element == UInt8 {
    public var unicodeScalars: AsyncUnicodeScalarSequence<Self> { AsyncUnicodeScalarSequence(base: self) }
    public var characters: AsyncCharacterSequence<Self> { AsyncCharacterSequence(underlying: unicodeScalars) }
    public var lines: AsyncLineSequence<Self> { AsyncLineSequence(base: self) }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension URL {
    /// as linhas do recurso (o mesmo que resourceBytes.lines)
    public var lines: AsyncLineSequence<URL.AsyncBytes> { resourceBytes.lines }
}
