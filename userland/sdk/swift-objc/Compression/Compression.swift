// mOS — overlay Swift "Compression" (libswiftCompression.dylib) da variante com interop ObjC. A API é a do SDK
// (Algorithm, FilterOperation, FilterError, OutputFilter, InputFilter); o corpo segue o overlay Compression do projeto
// Swift 5.2.5 (stdlib/public/Darwin/Compression, Apache 2.0 com Runtime Library Exception), com o que o macOS
// acrescentou depois: .lzbitmap, .brotli e Algorithm: CaseIterable. O fluxo é o compression_stream_* do libcompression
// do mOS (userland/frameworks/libcompression, também no libSystem). LZBITMAP não tem codec no mOS: o init do filtro
// lança FilterError.invalidState, como o macOS com um algoritmo que o compression_stream não aceita.

import Darwin
import Foundation
@_exported import Compression

public enum Algorithm: CaseIterable, RawRepresentable {
    case lzfse
    case zlib
    case lz4
    case lzma
    case lzbitmap
    case brotli

    public init?(rawValue: compression_algorithm) {
        switch rawValue {
        case COMPRESSION_LZFSE: self = .lzfse
        case COMPRESSION_ZLIB: self = .zlib
        case COMPRESSION_LZ4: self = .lz4
        case COMPRESSION_LZMA: self = .lzma
        case COMPRESSION_LZBITMAP: self = .lzbitmap
        case COMPRESSION_BROTLI: self = .brotli
        default: return nil
        }
    }

    public var rawValue: compression_algorithm {
        switch self {
        case .lzfse: return COMPRESSION_LZFSE
        case .zlib: return COMPRESSION_ZLIB
        case .lz4: return COMPRESSION_LZ4
        case .lzma: return COMPRESSION_LZMA
        case .lzbitmap: return COMPRESSION_LZBITMAP
        case .brotli: return COMPRESSION_BROTLI
        }
    }

    public static var allCases: [Algorithm] { [.lzfse, .zlib, .lz4, .lzma, .lzbitmap, .brotli] }
}

public enum FilterOperation: RawRepresentable {
    case compress
    case decompress

    public init?(rawValue: compression_stream_operation) {
        switch rawValue {
        case COMPRESSION_STREAM_ENCODE: self = .compress
        case COMPRESSION_STREAM_DECODE: self = .decompress
        default: return nil
        }
    }

    public var rawValue: compression_stream_operation {
        switch self {
        case .compress: return COMPRESSION_STREAM_ENCODE
        case .decompress: return COMPRESSION_STREAM_DECODE
        }
    }
}

public enum FilterError: Error {
    /// o fluxo não pôde ser criado (algoritmo sem suporte) ou foi usado fora de ordem
    case invalidState
    /// os dados de entrada estão corrompidos, ou houve escrita depois do fim
    case invalidData
}

extension Algorithm: Equatable {}
extension Algorithm: Hashable {}
extension FilterOperation: Equatable {}
extension FilterOperation: Hashable {}
extension FilterError: Equatable {}
extension FilterError: Hashable {}

extension compression_stream {
    /// um compression_stream inicializado (ponteiros de sentinela, como o overlay original) para a operação e o algoritmo
    internal init(operation: FilterOperation, algorithm: Algorithm) throws {
        self.init(dst_ptr: UnsafeMutablePointer<UInt8>(bitPattern: -1)!, dst_size: 0,
                  src_ptr: UnsafePointer<UInt8>(bitPattern: -1)!, src_size: 0, state: nil)
        let status = compression_stream_init(&self, operation.rawValue, algorithm.rawValue)
        guard status == COMPRESSION_STATUS_OK else { throw FilterError.invalidState }
    }
}

public class OutputFilter {
    private var _stream: compression_stream
    private var _buf: UnsafeMutablePointer<UInt8>
    private let _bufCapacity: Int
    private let _writeFunc: (Data?) throws -> Void
    private var _finalized = false

    /// filtro de saída: os dados escritos com write(_:) saem processados, aos pedaços, pela closure writeFunc
    public init(_ operation: FilterOperation, using algorithm: Algorithm, bufferCapacity: Int = 65536,
                writingTo writeFunc: @escaping (Data?) throws -> Void) throws {
        _stream = try compression_stream(operation: operation, algorithm: algorithm)
        _bufCapacity = Swift.max(bufferCapacity, 1)
        _buf = UnsafeMutablePointer<UInt8>.allocate(capacity: _bufCapacity)
        _writeFunc = writeFunc
    }

    /// manda dados ao filtro; nil ou vazio é o mesmo que finalize(). Escrever depois do fim é invalidData.
    public func write<D: DataProtocol>(_ data: D?) throws {
        guard let data = data, !data.isEmpty else { try finalize(); return }
        if _finalized { throw FilterError.invalidData }
        for region in data.regions {
            try region.withUnsafeBytes { (raw: UnsafeRawBufferPointer) in
                guard let base = raw.baseAddress, raw.count > 0 else { return }
                _stream.src_ptr = base.assumingMemoryBound(to: UInt8.self)
                _stream.src_size = raw.count
                while _stream.src_size > 0 { _ = try _process(finalizing: false) }
            }
        }
    }

    /// esvazia o fluxo: o resto da saída vai para a closure e, no fim, a closure recebe nil uma última vez
    public func finalize() throws {
        if _finalized { return }
        _stream.src_size = 0
        var status = COMPRESSION_STATUS_OK
        while status != COMPRESSION_STATUS_END { status = try _process(finalizing: true) }
        _finalized = true
        try _writeFunc(nil)
    }

    deinit {
        try? finalize()
        _buf.deallocate()
        compression_stream_destroy(&_stream)
    }

    private func _process(finalizing: Bool) throws -> compression_status {
        _stream.dst_ptr = _buf
        _stream.dst_size = _bufCapacity
        let status = compression_stream_process(&_stream, finalizing ? Int32(COMPRESSION_STREAM_FINALIZE.rawValue) : 0)
        guard status != COMPRESSION_STATUS_ERROR else { throw FilterError.invalidData }
        let written = _bufCapacity - _stream.dst_size
        if written > 0 { try _writeFunc(Data(bytes: _buf, count: written)) }
        return status
    }
}

public class InputFilter<D: DataProtocol> {
    /// leitor de um DataProtocol região por região
    private final class _Buffer {
        private let _data: D
        private var _remaining: Int
        private var _regionIndex: D.Regions.Index
        private var _regionRemaining = 0

        init(_ data: D) throws {
            _data = data
            _remaining = data.count
            _regionIndex = data.regions.startIndex
            if _regionIndex != data.regions.endIndex { _regionRemaining = data.regions[_regionIndex].count }
            try advance(by: 0)
        }

        var remaining: Int { _remaining }

        func withUnsafeBytes<R>(_ body: (UnsafeRawBufferPointer) throws -> R) rethrows -> R {
            if _remaining == 0 { return try body(UnsafeRawBufferPointer(start: nil, count: 0)) }
            return try _data.regions[_regionIndex].withUnsafeBytes { (r: UnsafeRawBufferPointer) in
                try body(UnsafeRawBufferPointer(start: r.baseAddress! + (r.count - _regionRemaining), count: _regionRemaining))
            }
        }

        /// consome n bytes da região atual e pula para a próxima não vazia
        func advance(by n: Int) throws {
            if n > _regionRemaining { throw FilterError.invalidState }
            _regionRemaining -= n
            _remaining -= n
            let r = _data.regions
            while _regionRemaining == 0 {
                r.formIndex(after: &_regionIndex)
                if _regionIndex == r.endIndex { break }
                _regionRemaining = r[_regionIndex].count
            }
            if _remaining != 0 && _regionRemaining == 0 { throw FilterError.invalidState }
        }
    }

    private let _readCapacity: Int
    private let _readFunc: (Int) throws -> D?
    private var _stream: compression_stream
    private var _buf: _Buffer? = nil
    private var _eofReached = false
    private var _endReached = false

    /// filtro de entrada: readData(ofLength:) tira dados de readFunc (nil ou vazio é o fim) e devolve o processado
    public init(_ operation: FilterOperation, using algorithm: Algorithm, bufferCapacity: Int = 65536,
                readingFrom readFunc: @escaping (Int) throws -> D?) throws {
        _stream = try compression_stream(operation: operation, algorithm: algorithm)
        _readCapacity = bufferCapacity
        _readFunc = readFunc
    }

    /// até count bytes processados; nil quando toda a saída já foi lida
    public func readData(ofLength count: Int) throws -> Data? {
        precondition(count > 0, "number of bytes to read can't be 0")
        if _endReached { return nil }
        var result = Data(count: count)
        try result.withUnsafeMutableBytes { (dst: UnsafeMutableRawBufferPointer) in
            _stream.dst_ptr = dst.baseAddress!.assumingMemoryBound(to: UInt8.self)
            _stream.dst_size = count
            while _stream.dst_size > 0 && !_endReached {
                if (_buf?.remaining ?? 0) == 0 && !_eofReached {
                    let data = try _readFunc(_readCapacity)
                    if let data = data, data.count > 0 { _buf = try _Buffer(data) } else { _eofReached = true; _buf = nil }
                }
                let flags = _eofReached ? Int32(COMPRESSION_STREAM_FINALIZE.rawValue) : 0
                if let buf = _buf {
                    try buf.withUnsafeBytes { (src: UnsafeRawBufferPointer) in
                        _stream.src_ptr = src.baseAddress.map { $0.assumingMemoryBound(to: UInt8.self) }
                            ?? UnsafePointer<UInt8>(bitPattern: -1)!
                        _stream.src_size = src.count
                        let status = compression_stream_process(&_stream, flags)
                        guard status != COMPRESSION_STATUS_ERROR else { throw FilterError.invalidData }
                        if status == COMPRESSION_STATUS_END { _endReached = true }
                        try buf.advance(by: src.count - _stream.src_size)
                    }
                } else {
                    _stream.src_size = 0
                    let status = compression_stream_process(&_stream, flags)
                    guard status != COMPRESSION_STATUS_ERROR else { throw FilterError.invalidData }
                    if status == COMPRESSION_STATUS_END { _endReached = true }
                }
            }
        }
        result.count = count - _stream.dst_size
        return result
    }

    deinit {
        compression_stream_destroy(&_stream)
    }
}
