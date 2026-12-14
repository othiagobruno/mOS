// mOS — overlay Swift da API nova de amostras do CoreMedia (onda 8 da cobertura do SDK): CMReadySampleBuffer<Content>
// (o núcleo, o de marcador só com Never e o de dados com CMReadOnlyDataBlockBuffer), os protocolos de conteúdo,
// ContentType, SampleAttachments, SampleProperties, SizePerSample, TimingPerSample e SamplePropertiesCollection,
// com as assinaturas do .swiftinterface da Apple. Por baixo fica um CMSampleBuffer clássico (libSystem); cada set
// monta um sample buffer novo, já que o CMSampleBuffer não muda tempos nem tamanhos depois de criado.
// Fora daqui, por dependerem do CoreVideo (CVReadOnlyPixelBuffer) ou do Foundation (URL, Data): DynamicContent,
// CMTaggedDynamicBuffer, CMSampleDataReference, attachments, HEVCTemporalInfo e os anexos do tipo Data.
import CoreFoundation
import CoreAudio

/// um objeto CF sem equivalente Swift sem o Foundation (CFData, CFDate...), guardado como veio
internal struct _CMObjetoCF: @unchecked Sendable {
    let objeto: AnyObject
}

/// o valor Swift de um objeto CF, como a ponte do Foundation faria
internal func _cmSendavel(_ o: AnyObject) -> any Sendable {
    let t = CFGetTypeID(o)
    if t == CFBooleanGetTypeID() { return CFBooleanGetValue(unsafeBitCast(o, to: CFBoolean.self)) }
    if t == CFNumberGetTypeID() {
        if CFNumberIsFloatType(unsafeBitCast(o, to: CFNumber.self)) { return _cmDouble(o) ?? 0 }
        return Int(_cmInt64(o) ?? 0)
    }
    if t == CFStringGetTypeID() { return _cmString(unsafeBitCast(o, to: CFString.self)) }
    if t == CFDictionaryGetTypeID() { return _cmDicionarioSwift(unsafeBitCast(o, to: CFDictionary.self)) }
    if t == CFArrayGetTypeID() { return _cmElements(unsafeBitCast(o, to: CFArray.self)).map(_cmSendavel) }
    return _CMObjetoCF(objeto: o)
}

internal func _cmDicionarioSwift(_ d: CFDictionary) -> [String: any Sendable] {
    var r: [String: any Sendable] = [:]
    for (k, v) in _cmPairs(d) { r[_cmString(k)] = _cmSendavel(v) }
    return r
}

/// igualdade de valores de anexo (Bool, números, String, dicionários, listas e objetos CF)
internal func _cmIgual(_ a: any Sendable, _ b: any Sendable) -> Bool {
    switch (a, b) {
    case let (x as Bool, y as Bool): return x == y
    case let (x as Int, y as Int): return x == y
    case let (x as Double, y as Double): return x == y
    case let (x as Int, y as Double): return Double(x) == y
    case let (x as Double, y as Int): return x == Double(y)
    case let (x as String, y as String): return x == y
    case let (x as _CMObjetoCF, y as _CMObjetoCF): return CFEqual(x.objeto, y.objeto)
    case let (x as [String: any Sendable], y as [String: any Sendable]):
        guard x.count == y.count else { return false }
        for (k, v) in x {
            guard let w = y[k], _cmIgual(v, w) else { return false }
        }
        return true
    case let (x as [any Sendable], y as [any Sendable]):
        return x.count == y.count && zip(x, y).allSatisfy { _cmIgual($0, $1) }
    default:
        return String(describing: a) == String(describing: b)
    }
}

// ---------------------------------------------------------------- tipos de conteúdo

extension CMSampleBuffer {
    public enum ContentType: Sendable, Hashable {
        case markerOnly
        case sampleReference
        case dataBuffer
        case pixelBuffer
        case taggedBuffers
    }

    public protocol Content: Sendable {}
    public protocol MultiSampleContent: CMSampleBuffer.Content {}
    public protocol ContentWithFormatDescription: CMSampleBuffer.Content {}

    public var contentType: CMSampleBuffer.ContentType {
        if CMSampleBufferGetTaggedBufferGroup(self) != nil { return .taggedBuffers }
        if CMSampleBufferGetImageBuffer(self) != nil { return .pixelBuffer }
        if CMSampleBufferGetDataBuffer(self) != nil { return .dataBuffer }
        if CMGetAttachment(self, kCMSampleBufferAttachmentKey_SampleReferenceURL, nil) != nil { return .sampleReference }
        return .markerOnly
    }
}

extension Never: CMSampleBuffer.Content {}

extension CMReadOnlyDataBlockBuffer: CMSampleBuffer.MultiSampleContent, CMSampleBuffer.ContentWithFormatDescription {}

// ---------------------------------------------------------------- anexos

extension CMSampleBuffer {
    public struct SampleAttachments: Sendable, Equatable {
        internal var _d: [String: any Sendable]

        public init(_ dictionaryRepresentation: [String: any Sendable] = [:]) { _d = dictionaryRepresentation }

        public var dictionaryRepresentation: [String: any Sendable] { _d }

        public subscript(rawAttachment key: String) -> (any Sendable)? {
            get { _d[key] }
            set { _d[key] = newValue }
        }

        internal func _bool(_ k: CFString) -> Bool? { _d[_cmString(k)] as? Bool }
        internal mutating func _setBool(_ k: CFString, _ v: Bool?) { _d[_cmString(k)] = v }
        internal func _int(_ k: CFString) -> Int? {
            switch _d[_cmString(k)] {
            case let i as Int: return i
            case let d as Double: return Int(d)
            default: return nil
            }
        }
        internal mutating func _setInt(_ k: CFString, _ v: Int?) { _d[_cmString(k)] = v }

        public var isNotSync: Bool {
            get { _bool(kCMSampleAttachmentKey_NotSync) ?? false }
            set { _setBool(kCMSampleAttachmentKey_NotSync, newValue ? true : nil) }
        }
        public var isPartialSync: Bool {
            get { _bool(kCMSampleAttachmentKey_PartialSync) ?? false }
            set { _setBool(kCMSampleAttachmentKey_PartialSync, newValue ? true : nil) }
        }
        public var hasRedundantCoding: Bool? {
            get { _bool(kCMSampleAttachmentKey_HasRedundantCoding) }
            set { _setBool(kCMSampleAttachmentKey_HasRedundantCoding, newValue) }
        }
        public var isDependedOnByOthers: Bool? {
            get { _bool(kCMSampleAttachmentKey_IsDependedOnByOthers) }
            set { _setBool(kCMSampleAttachmentKey_IsDependedOnByOthers, newValue) }
        }
        public var dependsOnOthers: Bool? {
            get { _bool(kCMSampleAttachmentKey_DependsOnOthers) }
            set { _setBool(kCMSampleAttachmentKey_DependsOnOthers, newValue) }
        }
        public var earlierDisplayTimesAllowed: Bool? {
            get { _bool(kCMSampleAttachmentKey_EarlierDisplayTimesAllowed) }
            set { _setBool(kCMSampleAttachmentKey_EarlierDisplayTimesAllowed, newValue) }
        }
        public var displayImmediately: Bool {
            get { _bool(kCMSampleAttachmentKey_DisplayImmediately) ?? false }
            set { _setBool(kCMSampleAttachmentKey_DisplayImmediately, newValue ? true : nil) }
        }
        public var doNotDisplay: Bool {
            get { _bool(kCMSampleAttachmentKey_DoNotDisplay) ?? false }
            set { _setBool(kCMSampleAttachmentKey_DoNotDisplay, newValue ? true : nil) }
        }
        public var hevcTemporalSubLayerAccess: Bool {
            get { _bool(kCMSampleAttachmentKey_HEVCTemporalSubLayerAccess) ?? false }
            set { _setBool(kCMSampleAttachmentKey_HEVCTemporalSubLayerAccess, newValue ? true : nil) }
        }
        public var hevcStepwiseTemporalSubLayerAccess: Bool {
            get { _bool(kCMSampleAttachmentKey_HEVCStepwiseTemporalSubLayerAccess) ?? false }
            set { _setBool(kCMSampleAttachmentKey_HEVCStepwiseTemporalSubLayerAccess, newValue ? true : nil) }
        }
        public var hevcSyncSampleNALUnitType: Int? {
            get { _int(kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType) }
            set { _setInt(kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType, newValue) }
        }
        public var audioIndependentSampleDecoderRefreshCount: Int? {
            get { _int(kCMSampleAttachmentKey_AudioIndependentSampleDecoderRefreshCount) }
            set { _setInt(kCMSampleAttachmentKey_AudioIndependentSampleDecoderRefreshCount, newValue) }
        }
        public var postDecodeProcessingMetadata: [String: any Sendable]? {
            get { _d[_cmString(kCMSampleAttachmentKey_PostDecodeProcessingMetadata)] as? [String: any Sendable] }
            set { _d[_cmString(kCMSampleAttachmentKey_PostDecodeProcessingMetadata)] = newValue }
        }

        public static func == (a: CMSampleBuffer.SampleAttachments, b: CMSampleBuffer.SampleAttachments) -> Bool {
            _cmIgual(a._d, b._d)
        }
    }

    public struct SampleProperties: Sendable, Equatable {
        public var size: Int?
        public var timing: CMSampleTimingInfo
        public var attachments: CMSampleBuffer.SampleAttachments

        public init(size: Int? = nil, timing: CMSampleTimingInfo, attachments: CMSampleBuffer.SampleAttachments = .init()) {
            self.size = size
            self.timing = timing
            self.attachments = attachments
        }

        public static func == (a: CMSampleBuffer.SampleProperties, b: CMSampleBuffer.SampleProperties) -> Bool {
            a.size == b.size && a.timing == b.timing && a.attachments == b.attachments
        }
    }

    public enum SizePerSample: Sendable {
        case distinct([Int])
        case uniform(Int)

        internal func _tamanho(_ i: Int) -> Int {
            switch self {
            case .distinct(let a): return i < a.count ? a[i] : 0
            case .uniform(let n): return n
            }
        }
    }

    public enum TimingPerSample: Sendable {
        case distinct([CMSampleTimingInfo])
        case sequential(startingAt: CMSampleTimingInfo)

        internal func _tempo(_ i: Int) -> CMSampleTimingInfo {
            switch self {
            case .distinct(let a):
                return i < a.count ? a[i] : CMSampleTimingInfo(duration: .invalid, presentationTimeStamp: .invalid,
                                                               decodeTimeStamp: .invalid)
            case .sequential(let t):
                if i == 0 { return t }
                let passo = CMTimeMultiply(t.duration, Int32(clamping: i))
                return CMSampleTimingInfo(duration: t.duration,
                                          presentationTimeStamp: t.presentationTimeStamp.isValid
                                              ? t.presentationTimeStamp + passo : t.presentationTimeStamp,
                                          decodeTimeStamp: t.decodeTimeStamp.isValid
                                              ? t.decodeTimeStamp + passo : t.decodeTimeStamp)
            }
        }
    }

    public struct SamplePropertiesCollection: Sendable, RandomAccessCollection, MutableCollection {
        public typealias Index = Int
        public typealias Indices = Range<Int>
        public typealias Element = CMSampleBuffer.SampleProperties

        internal var _n: Int
        internal var _tam: CMSampleBuffer.SizePerSample?
        internal var _tempos: CMSampleBuffer.TimingPerSample?
        internal var _anexos: [CMSampleBuffer.SampleAttachments]?

        public init() {
            _n = 0
            _tam = nil
            _tempos = nil
            _anexos = nil
        }

        public init(sampleCount: Int, sizes: CMSampleBuffer.SizePerSample?, timings: CMSampleBuffer.TimingPerSample?,
                    attachments: [CMSampleBuffer.SampleAttachments]? = nil) {
            precondition(sampleCount >= 0, "SamplePropertiesCollection: sampleCount negativo")
            _n = sampleCount
            _tam = sizes
            _tempos = timings
            _anexos = attachments
        }

        public var sizes: CMSampleBuffer.SizePerSample? {
            get { _tam }
            set { _tam = newValue }
        }
        public var timings: CMSampleBuffer.TimingPerSample? {
            get { _tempos }
            set { _tempos = newValue }
        }
        public var attachments: [CMSampleBuffer.SampleAttachments]? {
            get { _anexos }
            set { _anexos = newValue }
        }

        public var startIndex: Int { 0 }
        public var endIndex: Int { _n }
        public var count: Int { _n }

        public subscript(position: Int) -> CMSampleBuffer.SampleProperties {
            get {
                precondition(position >= 0 && position < _n, "SamplePropertiesCollection: índice fora")
                let t = _tempos?._tempo(position)
                    ?? CMSampleTimingInfo(duration: .invalid, presentationTimeStamp: .invalid, decodeTimeStamp: .invalid)
                let a = _anexos.map { position < $0.count ? $0[position] : .init() } ?? .init()
                return SampleProperties(size: _tam?._tamanho(position), timing: t, attachments: a)
            }
            set {
                precondition(position >= 0 && position < _n, "SamplePropertiesCollection: índice fora")
                if _tam != nil || newValue.size != nil {
                    var s = (0..<_n).map { _tam?._tamanho($0) ?? 0 }
                    s[position] = newValue.size ?? 0
                    _tam = .distinct(s)
                }
                var t = (0..<_n).map {
                    _tempos?._tempo($0)
                        ?? CMSampleTimingInfo(duration: .invalid, presentationTimeStamp: .invalid, decodeTimeStamp: .invalid)
                }
                t[position] = newValue.timing
                _tempos = .distinct(t)
                var a = (0..<_n).map { i in _anexos.map { i < $0.count ? $0[i] : .init() } ?? .init() }
                a[position] = newValue.attachments
                _anexos = a
            }
        }

        public typealias Iterator = IndexingIterator<CMSampleBuffer.SamplePropertiesCollection>
        public typealias SubSequence = Swift.Slice<CMSampleBuffer.SamplePropertiesCollection>
    }
}

extension CMSampleBuffer.SizePerSample: ExpressibleByArrayLiteral {
    public typealias ArrayLiteralElement = Int
    public init(arrayLiteral elements: Int...) { self = .distinct(elements) }
}

extension CMSampleBuffer.SizePerSample: Equatable {
    public static func == (lhs: CMSampleBuffer.SizePerSample, rhs: CMSampleBuffer.SizePerSample) -> Bool {
        switch (lhs, rhs) {
        case let (.distinct(a), .distinct(b)): return a == b
        case let (.uniform(a), .uniform(b)): return a == b
        default: return false
        }
    }
}

extension CMSampleBuffer.TimingPerSample: ExpressibleByArrayLiteral {
    public typealias ArrayLiteralElement = CMSampleTimingInfo
    public init(arrayLiteral elements: CMSampleTimingInfo...) { self = .distinct(elements) }
}

extension CMSampleBuffer.TimingPerSample: Equatable {
    public static func == (lhs: CMSampleBuffer.TimingPerSample, rhs: CMSampleBuffer.TimingPerSample) -> Bool {
        switch (lhs, rhs) {
        case let (.distinct(a), .distinct(b)): return a == b
        case let (.sequential(a), .sequential(b)): return a == b
        default: return false
        }
    }
}

extension CMSampleBuffer.SamplePropertiesCollection: ExpressibleByArrayLiteral {
    public typealias ArrayLiteralElement = CMSampleBuffer.SamplePropertiesCollection.Element

    public init(arrayLiteral elements: CMSampleBuffer.SampleProperties...) { self.init(elements) }

    public init(_ elements: some Collection<Element>) {
        let l = Array(elements)
        let tam: CMSampleBuffer.SizePerSample? = l.allSatisfy({ $0.size == nil }) ? nil : .distinct(l.map { $0.size ?? 0 })
        self.init(sampleCount: l.count, sizes: tam, timings: .distinct(l.map(\.timing)), attachments: l.map(\.attachments))
    }
}

extension CMSampleBuffer.SamplePropertiesCollection: Equatable {
    public static func == (lhs: CMSampleBuffer.SamplePropertiesCollection,
                           rhs: CMSampleBuffer.SamplePropertiesCollection) -> Bool {
        lhs.count == rhs.count && zip(lhs, rhs).allSatisfy { $0 == $1 }
    }
}

// ---------------------------------------------------------------- ponte com o CMSampleBuffer

/// as propriedades por amostra de um CMSampleBuffer
internal func _cmPropriedades(_ sb: CMSampleBuffer) -> CMSampleBuffer.SamplePropertiesCollection {
    let n = CMSampleBufferGetNumSamples(sb)
    let tam = (try? sb.sampleSizes()) ?? []
    let sizes: CMSampleBuffer.SizePerSample? =
        tam.isEmpty ? nil : (tam.count > 1 && tam.allSatisfy { $0 == tam[0] } ? .uniform(tam[0]) : .distinct(tam))
    let t = (try? sb.sampleTimingInfos()) ?? []
    let timings: CMSampleBuffer.TimingPerSample? = t.isEmpty ? nil : .distinct(t)
    var anexos: [CMSampleBuffer.SampleAttachments]?
    if let arr = CMSampleBufferGetSampleAttachmentsArray(sb, false) {
        anexos = _cmElements(arr).map { CMSampleBuffer.SampleAttachments(_cmDicionarioSwift(unsafeBitCast($0, to: CFDictionary.self))) }
    }
    return CMSampleBuffer.SamplePropertiesCollection(sampleCount: n, sizes: sizes, timings: timings, attachments: anexos)
}

/// grava os anexos por amostra nos dicionários do próprio sample buffer
internal func _cmGravarAnexos(_ sb: CMSampleBuffer, _ anexos: [CMSampleBuffer.SampleAttachments]?) {
    guard let anexos, let arr = CMSampleBufferGetSampleAttachmentsArray(sb, true) else { return }
    for (i, o) in _cmElements(arr).enumerated() where i < anexos.count {
        let d = unsafeBitCast(o, to: CFMutableDictionary.self)
        for (k, v) in anexos[i]._d {
            let ck = _cmCFString(k)
            let cv = _cmObjetoCF(v)
            withExtendedLifetime((ck, cv)) {
                CFDictionarySetValue(d, Unmanaged.passUnretained(ck).toOpaque(), Unmanaged.passUnretained(cv).toOpaque())
            }
        }
    }
}

/// um sample buffer pronto com dados, descrição e propriedades por amostra
internal func _cmAmostraPronta(_ dados: CMBlockBuffer?, _ formato: CMFormatDescription?,
                               _ p: CMSampleBuffer.SamplePropertiesCollection) -> CMSampleBuffer {
    let n = p.count
    let tempos: [CMSampleTimingInfo] = p.timings.map { t in (0..<Swift.max(n, 1)).map { t._tempo($0) } } ?? []
    var tamanhos: [Int] = []
    switch p.sizes {
    case .uniform(let s)?: tamanhos = [s]
    case .distinct(let a)?: tamanhos = a
    case nil: break
    }
    var out: CMSampleBuffer?
    let st = tempos.withUnsafeBufferPointer { t in
        tamanhos.withUnsafeBufferPointer { z in
            CMSampleBufferCreateReady(nil, dados, formato, n, t.count, t.baseAddress, z.count, z.baseAddress, &out)
        }
    }
    guard st == 0, let out else { preconditionFailure("CMReadySampleBuffer: CMSampleBufferCreateReady devolveu \(st)") }
    _cmGravarAnexos(out, p.attachments)
    return out
}

/// o mesmo sample buffer com outra descrição ou outras propriedades (dados e imagem iguais)
internal func _cmRefeito(_ sb: CMSampleBuffer, formato: CMFormatDescription?,
                         propriedades p: CMSampleBuffer.SamplePropertiesCollection) -> CMSampleBuffer {
    if let img = CMSampleBufferGetImageBuffer(sb), let formato {
        var t = p.isEmpty ? (try? sb.sampleTimingInfo(at: 0))
            ?? CMSampleTimingInfo(duration: .invalid, presentationTimeStamp: .invalid, decodeTimeStamp: .invalid)
            : p[0].timing
        var out: CMSampleBuffer?
        let st = CMSampleBufferCreateReadyWithImageBuffer(nil, img, formato, &t, &out)
        guard st == 0, let out else {
            preconditionFailure("CMReadySampleBuffer: CMSampleBufferCreateReadyWithImageBuffer devolveu \(st)")
        }
        _cmGravarAnexos(out, p.attachments)
        return out
    }
    return _cmAmostraPronta(CMSampleBufferGetDataBuffer(sb), formato, p)
}

/// um sample buffer só de marcador
internal func _cmMarcador(_ instante: CMTime, _ duracao: CMTime) -> CMSampleBuffer {
    var t = CMSampleTimingInfo(duration: duracao, presentationTimeStamp: instante, decodeTimeStamp: .invalid)
    var out: CMSampleBuffer?
    let st = CMSampleBufferCreateReady(nil, nil, nil, 0, 1, &t, 0, nil, &out)
    guard st == 0, let out else { preconditionFailure("CMReadySampleBuffer(markerAt:): OSStatus \(st)") }
    return out
}

// ---------------------------------------------------------------- CMReadySampleBuffer

public struct CMReadySampleBuffer<Content>: @unchecked Sendable where Content: CMSampleBuffer.Content {
    internal var _sb: CMSampleBuffer

    internal init(_sb: CMSampleBuffer) { self._sb = _sb }

    public var contentType: CMSampleBuffer.ContentType { _sb.contentType }

    public func withUnsafeSampleBuffer<R: ~Copyable>(_ body: (CMSampleBuffer) throws -> sending R) rethrows -> sending R {
        try body(_sb)
    }

    @_disfavoredOverload
    public var formatDescription: CMFormatDescription? { CMSampleBufferGetFormatDescription(_sb) }

    public var duration: CMTime { CMSampleBufferGetDuration(_sb) }
    public var presentationTimeStamp: CMTime { CMSampleBufferGetPresentationTimeStamp(_sb) }
    public var decodeTimeStamp: CMTime { CMSampleBufferGetDecodeTimeStamp(_sb) }
    public var outputDuration: CMTime { CMSampleBufferGetOutputDuration(_sb) }

    public var outputPresentationTimeStamp: CMTime {
        get { CMSampleBufferGetOutputPresentationTimeStamp(_sb) }
        set {
            var c: CMSampleBuffer?
            let st = CMSampleBufferCreateCopy(nil, _sb, &c)
            guard st == 0, let c else { preconditionFailure("CMReadySampleBuffer: CMSampleBufferCreateCopy devolveu \(st)") }
            _ = CMSampleBufferSetOutputPresentationTimeStamp(c, newValue)
            _sb = c
        }
    }

    public var outputDecodeTimeStamp: CMTime { CMSampleBufferGetOutputDecodeTimeStamp(_sb) }
}

extension CMReadySampleBuffer where Content: CMSampleBuffer.ContentWithFormatDescription {
    public var formatDescription: CMFormatDescription {
        get {
            guard let f = CMSampleBufferGetFormatDescription(_sb) else {
                preconditionFailure("CMReadySampleBuffer: sample buffer sem descrição de formato")
            }
            return f
        }
        set { _sb = _cmRefeito(_sb, formato: newValue, propriedades: _cmPropriedades(_sb)) }
    }
}

extension CMReadySampleBuffer where Content: CMSampleBuffer.MultiSampleContent {
    public var sampleCount: Int { CMSampleBufferGetNumSamples(_sb) }

    public var sampleProperties: CMSampleBuffer.SamplePropertiesCollection {
        get { _cmPropriedades(_sb) }
        _modify {
            var p = _cmPropriedades(_sb)
            yield &p
            _sb = _cmRefeito(_sb, formato: CMSampleBufferGetFormatDescription(_sb), propriedades: p)
        }
    }

    public var totalSampleSize: Int { CMSampleBufferGetTotalSampleSize(_sb) }

    public var outputSampleTimings: CMSampleBuffer.TimingPerSample? {
        guard let t = try? _sb.outputSampleTimingInfos(), !t.isEmpty else { return nil }
        return .distinct(t)
    }

    public func splitSamples() -> [CMReadySampleBuffer<Content>] {
        guard let s = try? _sb.singleSampleBuffers() else { return [] }
        return s.map { CMReadySampleBuffer<Content>(_sb: $0) }
    }
}

extension CMReadySampleBuffer where Content == Never {
    public init(unsafeMarkerOnlySampleBuffer unsafeBuffer: sending CMSampleBuffer) {
        precondition(unsafeBuffer.contentType == .markerOnly, "CMReadySampleBuffer: o sample buffer tem conteúdo")
        self.init(_sb: unsafeBuffer)
    }

    public init(markerAt markerTime: CMTime, duration: CMTime = .invalid) {
        self.init(_sb: _cmMarcador(markerTime, duration))
    }

    public var markerTimeStamp: CMTime {
        get { CMSampleBufferGetPresentationTimeStamp(_sb) }
        set { _sb = _cmMarcador(newValue, CMSampleBufferGetDuration(_sb)) }
    }

    public var duration: CMTime {
        get { CMSampleBufferGetDuration(_sb) }
        set { _sb = _cmMarcador(CMSampleBufferGetPresentationTimeStamp(_sb), newValue) }
    }
}

extension CMReadySampleBuffer where Content == CMReadOnlyDataBlockBuffer {
    public init(unsafeWithDataBuffer unsafeBuffer: sending CMSampleBuffer) {
        precondition(unsafeBuffer.contentType == .dataBuffer, "CMReadySampleBuffer: o sample buffer não tem dados")
        self.init(_sb: unsafeBuffer)
    }

    public init(dataBuffer content: Content, formatDescription: CMFormatDescription,
                sampleProperties: CMSampleBuffer.SamplePropertiesCollection) {
        let bb = content.withUnsafeBlockBuffer { $0 }
        self.init(_sb: _cmAmostraPronta(bb, formatDescription, sampleProperties))
    }

    public init(audioDataBuffer content: Content, formatDescription: CMAudioFormatDescription, sampleCount: Int,
                presentationTimeStamp: CMTime) {
        let bb = content.withUnsafeBlockBuffer { $0 }
        var out: CMSampleBuffer?
        let st = CMAudioSampleBufferCreateReadyWithPacketDescriptions(nil, bb, formatDescription, sampleCount,
                                                                      presentationTimeStamp, nil, &out)
        guard st == 0, let out else { preconditionFailure("CMReadySampleBuffer(audioDataBuffer:): OSStatus \(st)") }
        self.init(_sb: out)
    }

    public init(compressedAudioDataBuffer content: Content, formatDescription: CMAudioFormatDescription,
                presentationTimeStamp: CMTime, packetDescriptions: [AudioStreamPacketDescription]) {
        let bb = content.withUnsafeBlockBuffer { $0 }
        var out: CMSampleBuffer?
        let st = packetDescriptions.withUnsafeBufferPointer { p in
            CMAudioSampleBufferCreateReadyWithPacketDescriptions(nil, bb, formatDescription, p.count,
                                                                 presentationTimeStamp,
                                                                 p.isEmpty ? nil : p.baseAddress, &out)
        }
        guard st == 0, let out else {
            preconditionFailure("CMReadySampleBuffer(compressedAudioDataBuffer:): OSStatus \(st)")
        }
        self.init(_sb: out)
    }

    public var content: CMReadOnlyDataBlockBuffer {
        get {
            guard let bb = CMSampleBufferGetDataBuffer(_sb) else {
                preconditionFailure("CMReadySampleBuffer: sample buffer sem dados")
            }
            return CMReadOnlyDataBlockBuffer(unsafeBlockBuffer: bb)
        }
        set {
            let bb = newValue.withUnsafeBlockBuffer { $0 }
            _sb = _cmAmostraPronta(bb, CMSampleBufferGetFormatDescription(_sb), _cmPropriedades(_sb))
        }
    }

    public var audioStreamPacketDescriptions: [AudioStreamPacketDescription]? {
        guard let p = try? _sb.audioStreamPacketDescriptions(), !p.isEmpty else { return nil }
        return p
    }

    public func copyPCMData(fromRange range: Range<Int>, into bufferList: UnsafeMutablePointer<AudioBufferList>) throws {
        try _sb.copyPCMData(fromRange: range, into: bufferList)
    }
}
