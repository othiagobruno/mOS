// mOS — onda 12 da cobertura do SDK: o que faltava do CMFormatDescription e só entra com o Foundation (Data) e o
// CoreAudio (ManagedAudioChannelLayout): cookie mágico, layout e lista de formatos de áudio, conjuntos de parâmetros
// H.264/HEVC, coleções de tags, a comparação com um buffer de imagem e os inits correspondentes da trampolina, com as
// assinaturas do .swiftinterface da Apple. Por baixo, as funções C do libSystem declaradas em
// include/CoreMedia_onda12.h (openbot_cm.c, cm_amostra.c, avwriter.c, avcapture.c e cm_tag.c).
// Fica de fora o CameraCalibrationDataLensCollection: os campos são matrix_float3x3, e importar o simd aqui pede
// -D__CLANG_TGMATH_H no CoreMedia e em todo overlay que o importa.
import Foundation
import CoreAudio
import CoreVideo

// ---------------------------------------------------------------- áudio

extension CMFormatDescription {
    public var audioStreamBasicDescription: AudioStreamBasicDescription? {
        CMAudioFormatDescriptionGetStreamBasicDescription(self)?.pointee
    }

    public func withMagicCookie<R>(_ body: (UnsafeRawBufferPointer?) throws -> R) rethrows -> R {
        var n = 0
        guard let p = CMAudioFormatDescriptionGetMagicCookie(self, &n), n > 0 else { return try body(nil) }
        return try body(UnsafeRawBufferPointer(start: p, count: n))
    }

    public var magicCookie: Data? {
        withMagicCookie { b in b.map { Data($0) } }
    }

    public var audioChannelLayout: ManagedAudioChannelLayout? {
        var n = 0
        guard let p = CMAudioFormatDescriptionGetChannelLayout(self, &n) else { return nil }
        let descricoes = max(Int(p.pointee.mNumberChannelDescriptions), 1)
        var m = ManagedAudioChannelLayout(maximumDescriptions: descricoes)
        let tamanho = min(n > 0 ? n : AudioChannelLayout.sizeInBytes(maximumDescriptions: descricoes), m.sizeInBytes)
        m.withUnsafeMutablePointer { d in
            UnsafeMutableRawPointer(d).copyMemory(from: UnsafeRawPointer(p), byteCount: tamanho)
        }
        return m
    }

    public var audioFormatList: [AudioFormatListItem] {
        var n = 0
        guard let p = CMAudioFormatDescriptionGetFormatList(self, &n), n > 0 else { return [] }
        return Array(UnsafeBufferPointer(start: p, count: n / MemoryLayout<AudioFormatListItem>.stride))
    }

    public var richestDecodableFormat: AudioFormatListItem? {
        CMAudioFormatDescriptionGetRichestDecodableFormat(self)?.pointee
    }

    public var mostCompatibleFormat: AudioFormatListItem? {
        CMAudioFormatDescriptionGetMostCompatibleFormat(self)?.pointee
    }
}

/// o dicionário CF das extensões (ou NULL)
private func _cmExt(_ e: CMFormatDescription.Extensions?) -> CFDictionary? { e?._dictionary }

extension _CMFormatDescriptionInitTrampoline {
    public init(audioStreamBasicDescription: AudioStreamBasicDescription, layoutSize: Int,
                layout: UnsafePointer<AudioChannelLayout>?, magicCookie: Data?,
                extensions: CMFormatDescription.Extensions? = nil) throws {
        var asbd = audioStreamBasicDescription
        let cookie = magicCookie ?? Data()
        let f = try cookie.withUnsafeBytes { c in
            try _cmCriar {
                CMAudioFormatDescriptionCreate(nil, &asbd, layout == nil ? 0 : layoutSize, layout,
                                               c.count, c.count > 0 ? c.baseAddress : nil, _cmExt(extensions), $0)
            }
        }
        self.init(referencing: f)
    }

    public init(audioStreamBasicDescription: AudioStreamBasicDescription, layout: ManagedAudioChannelLayout? = nil,
                magicCookie: Data? = nil, extensions: CMFormatDescription.Extensions? = nil) throws {
        if let layout {
            let f = try layout.withUnsafePointer { p in
                try CMFormatDescription(audioStreamBasicDescription: audioStreamBasicDescription,
                                        layoutSize: layout.sizeInBytes, layout: p, magicCookie: magicCookie,
                                        extensions: extensions)
            }
            self.init(referencing: f)
        } else {
            let f = try CMFormatDescription(audioStreamBasicDescription: audioStreamBasicDescription, layoutSize: 0,
                                            layout: nil, magicCookie: magicCookie, extensions: extensions)
            self.init(referencing: f)
        }
    }

    public init(audioFormatDescriptionArray: [CMAudioFormatDescription]) throws {
        let f = try _cmCriar { CMAudioFormatDescriptionCreateSummary(nil, audioFormatDescriptionArray as CFArray, 0, $0) }
        self.init(referencing: f)
    }
}

// ---------------------------------------------------------------- vídeo

/// o conjunto de parâmetros i (H.264 ou HEVC, pelo subtipo), com a contagem e o tamanho do prefixo NAL
private func _cmConjunto(_ fd: CMFormatDescription, _ i: Int, _ p: UnsafeMutablePointer<UnsafePointer<UInt8>?>?,
                         _ tam: UnsafeMutablePointer<Int>?, _ n: UnsafeMutablePointer<Int>?,
                         _ nal: UnsafeMutablePointer<Int32>?) -> Int32 {
    if CMFormatDescriptionGetMediaSubType(fd) == 0x6876_6331 /* 'hvc1' */
        || CMFormatDescriptionGetMediaSubType(fd) == 0x6865_7631 /* 'hev1' */ {
        return CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(fd, i, p, tam, n, nal)
    }
    return CMVideoFormatDescriptionGetH264ParameterSetAtIndex(fd, i, p, tam, n, nal)
}

extension CMFormatDescription {
    public struct ParameterSetCollection: RandomAccessCollection {
        public typealias Element = Data
        public typealias Index = Int
        internal let _fd: CMFormatDescription?
        internal let _n: Int

        internal init(_ fd: CMFormatDescription?) {
            _fd = fd
            var n = 0
            if let fd, _cmConjunto(fd, 0, nil, nil, &n, nil) != 0 { n = 0 }
            _n = n
        }

        public var startIndex: Int { 0 }
        public var endIndex: Int { _n }

        public subscript(position: Int) -> Data {
            precondition(position >= 0 && position < _n, "índice fora do intervalo")
            var p: UnsafePointer<UInt8>?
            var t = 0
            guard let fd = _fd, _cmConjunto(fd, position, &p, &t, nil, nil) == 0, let p else { return Data() }
            return Data(bytes: p, count: t)
        }

        public typealias Indices = Range<Int>
        public typealias Iterator = IndexingIterator<CMFormatDescription.ParameterSetCollection>
        public typealias SubSequence = Slice<CMFormatDescription.ParameterSetCollection>
    }

    public var nalUnitHeaderLength: Int? {
        var nal: Int32 = 0
        guard _cmConjunto(self, 0, nil, nil, nil, &nal) == 0, nal > 0 else { return nil }
        return Int(nal)
    }

    public var parameterSets: CMFormatDescription.ParameterSetCollection { ParameterSetCollection(self) }

    public func matchesImageBuffer(_ imageBuffer: CVImageBuffer) -> Bool {
        CMVideoFormatDescriptionMatchesImageBuffer(self, imageBuffer)
    }

    public var tagCollections: [[CMTag]]? {
        var a: CFArray?
        guard CMVideoFormatDescriptionCopyTagCollectionArray(self, &a) == 0, let a else { return nil }
        let lista = a as NSArray
        var r: [[CMTag]] = []
        for i in 0..<lista.count {
            let o = lista.object(at: i) as AnyObject
            r.append(_cmTags(unsafeBitCast(o, to: CMTagCollection.self)))
        }
        return r
    }
}

extension CMFormatDescription.ParameterSetCollection: @unchecked Sendable {}

/// cria a descrição a partir de conjuntos de parâmetros (ponteiros vivos só dentro da chamada)
private func _cmDeConjuntos(_ conjuntos: [Data],
                            _ cria: (Int, UnsafePointer<UnsafePointer<UInt8>>, UnsafePointer<Int>) -> Int32) throws {
    guard !conjuntos.isEmpty else { throw CMFormatDescription.Error.invalidParameter }
    let copias = conjuntos.map { d -> UnsafeMutablePointer<UInt8> in
        let m = UnsafeMutablePointer<UInt8>.allocate(capacity: max(d.count, 1))
        d.copyBytes(to: m, count: d.count)
        return m
    }
    defer { for m in copias { m.deallocate() } }
    let ponteiros = copias.map { UnsafePointer($0) }
    let tamanhos = conjuntos.map { $0.count }
    var st: Int32 = 0
    ponteiros.withUnsafeBufferPointer { p in
        tamanhos.withUnsafeBufferPointer { t in st = cria(conjuntos.count, p.baseAddress!, t.baseAddress!) }
    }
    try _cmCheck(st)
}

/// a descrição de um pixel buffer (o init da Apple não lança): a do CMVideoFormatDescriptionCreateForImageBuffer, ou,
/// se ela falhar, a de vídeo cru com o formato e o tamanho do buffer
private func _cmDescricaoDoPixelBuffer(_ b: CVPixelBuffer) -> CMFormatDescription {
    var fd: CMFormatDescription?
    if CMVideoFormatDescriptionCreateForImageBuffer(nil, b, &fd) == 0, let fd { return fd }
    _ = CMVideoFormatDescriptionCreate(nil, CVPixelBufferGetPixelFormatType(b), Int32(clamping: CVPixelBufferGetWidth(b)),
                                       Int32(clamping: CVPixelBufferGetHeight(b)), nil, &fd)
    return fd!
}

extension _CMFormatDescriptionInitTrampoline {
    public init(imageBuffer: CVImageBuffer) throws {
        let f = try _cmCriar { CMVideoFormatDescriptionCreateForImageBuffer(nil, imageBuffer, $0) }
        self.init(referencing: f)
    }

    public init(pixelBuffer: CVReadOnlyPixelBuffer) {
        self.init(referencing: pixelBuffer.withUnsafeBuffer { _cmDescricaoDoPixelBuffer($0) })
    }

    public init(pixelBuffer: borrowing CVMutablePixelBuffer) {
        self.init(referencing: pixelBuffer.withUnsafeBuffer { _cmDescricaoDoPixelBuffer($0) })
    }

    public init(h264ParameterSets: [Data], nalUnitHeaderLength: Int = 4) throws {
        var fd: CMFormatDescription?
        try _cmDeConjuntos(h264ParameterSets) { n, p, t in
            CMVideoFormatDescriptionCreateFromH264ParameterSets(nil, n, p, t, Int32(nalUnitHeaderLength), &fd)
        }
        guard let f = fd else { throw CMFormatDescription.Error.invalidParameter }
        self.init(referencing: f)
    }

    public init(hevcParameterSets: [Data], nalUnitHeaderLength: Int = 4,
                extensions: CMFormatDescription.Extensions? = nil) throws {
        var fd: CMFormatDescription?
        try _cmDeConjuntos(hevcParameterSets) { n, p, t in
            CMVideoFormatDescriptionCreateFromHEVCParameterSets(nil, n, p, t, Int32(nalUnitHeaderLength),
                                                                _cmExt(extensions), &fd)
        }
        guard let f = fd else { throw CMFormatDescription.Error.invalidParameter }
        self.init(referencing: f)
    }
}

// ---------------------------------------------------------------- metadados

extension _CMFormatDescriptionInitTrampoline {
    public init(sourceMetadata: CMFormatDescription, specifications: [[String: AnyObject]]) throws {
        let specs = specifications.map { d -> NSDictionary in
            let m = NSMutableDictionary()
            for (k, v) in d { m.setObject(v, forKey: k as NSString) }
            return m
        }
        let f = try _cmCriar {
            CMMetadataFormatDescriptionCreateWithMetadataFormatDescriptionAndMetadataSpecifications(
                nil, sourceMetadata, specs as NSArray as CFArray, $0)
        }
        self.init(referencing: f)
    }
}
