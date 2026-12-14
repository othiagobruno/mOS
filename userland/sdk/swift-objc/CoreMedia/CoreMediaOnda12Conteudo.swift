// mOS — onda 12 da cobertura do SDK: os tipos de conteúdo do CMReadySampleBuffer que dependem do Foundation (URL,
// Data) e do CoreVideo (CVReadOnlyPixelBuffer): CMSampleBuffer.DynamicContent, CMSampleDataReference, o pixel buffer, a
// lista de CMTaggedDynamicBuffer, os anexos por amostra com Data (HEVCTemporalInfo, cryptor, HDR10+), o
// TimingPerSample.sequential, os bytes de um bloco como Data e o DataProtocol dos blocos, com as assinaturas do
// .swiftinterface da Apple. Por baixo, as funções C do libSystem de include/CoreMedia_onda8.h.
import Foundation
import CoreVideo

// ---------------------------------------------------------------- anexos por amostra com Data

/// um Data guardado como o CFData que o sample buffer devolve (o _cmSendavel embrulha o CFData em _CMObjetoCF)
private func _cmDadoAnexo(_ v: (any Sendable)?) -> Data? {
    switch v {
    case let d as Data: return d
    case let o as _CMObjetoCF: return (o.objeto as? NSData).map { Data._unconditionallyBridgeFromObjectiveC($0) }
    default: return nil
    }
}
private func _cmAnexoDeDado(_ d: Data?) -> (any Sendable)? {
    d.map { _CMObjetoCF(objeto: $0._bridgeToObjectiveC()) }
}

extension CMSampleBuffer {
    public struct HEVCTemporalInfo: Equatable, Sendable {
        public var temporalLayerID: Int
        public var profileSpace: Int
        public var tierFlag: Int
        public var profileIndex: Int
        public var profileCompatibilityFlags: Data?
        public var constraintIndicatorFlags: Data?
        public var levelIndex: Int

        public init(temporalLayerID: Int, profileSpace: Int, tierFlag: Int, profileIndex: Int,
                    profileCompatibilityFlags: Data?, constraintIndicatorFlags: Data?, levelIndex: Int) {
            self.temporalLayerID = temporalLayerID
            self.profileSpace = profileSpace
            self.tierFlag = tierFlag
            self.profileIndex = profileIndex
            self.profileCompatibilityFlags = profileCompatibilityFlags
            self.constraintIndicatorFlags = constraintIndicatorFlags
            self.levelIndex = levelIndex
        }

        public static func == (a: CMSampleBuffer.HEVCTemporalInfo, b: CMSampleBuffer.HEVCTemporalInfo) -> Bool {
            a.temporalLayerID == b.temporalLayerID && a.profileSpace == b.profileSpace && a.tierFlag == b.tierFlag
                && a.profileIndex == b.profileIndex && a.profileCompatibilityFlags == b.profileCompatibilityFlags
                && a.constraintIndicatorFlags == b.constraintIndicatorFlags && a.levelIndex == b.levelIndex
        }

        // as chaves kCMHEVCTemporalLevelInfoKey_* (os valores do macOS)
        fileprivate init?(_ d: [String: any Sendable]) {
            func n(_ k: String) -> Int? {
                switch d[k] {
                case let i as Int: return i
                case let x as Double: return Int(x)
                default: return nil
                }
            }
            guard let camada = n("TemporalLevel") else { return nil }
            self.init(temporalLayerID: camada, profileSpace: n("ProfileSpace") ?? 0, tierFlag: n("TierFlag") ?? 0,
                      profileIndex: n("ProfileIndex") ?? 0,
                      profileCompatibilityFlags: _cmDadoAnexo(d["ProfileCompatibilityFlags"]),
                      constraintIndicatorFlags: _cmDadoAnexo(d["ConstraintIndicatorFlags"]),
                      levelIndex: n("LevelIndex") ?? 0)
        }

        fileprivate var _dicionario: [String: any Sendable] {
            var d: [String: any Sendable] = ["TemporalLevel": temporalLayerID, "ProfileSpace": profileSpace,
                                             "TierFlag": tierFlag, "ProfileIndex": profileIndex,
                                             "LevelIndex": levelIndex]
            d["ProfileCompatibilityFlags"] = _cmAnexoDeDado(profileCompatibilityFlags)
            d["ConstraintIndicatorFlags"] = _cmAnexoDeDado(constraintIndicatorFlags)
            return d
        }
    }
}

extension CMSampleBuffer.SampleAttachments {
    public var hevcTemporalInfo: CMSampleBuffer.HEVCTemporalInfo? {
        get {
            (_d[_cmString(kCMSampleAttachmentKey_HEVCTemporalLevelInfo)] as? [String: any Sendable])
                .flatMap(CMSampleBuffer.HEVCTemporalInfo.init)
        }
        set { _d[_cmString(kCMSampleAttachmentKey_HEVCTemporalLevelInfo)] = newValue?._dicionario }
    }

    // kCMSampleAttachmentKey_CryptorSubsampleAuxiliaryData e _HDR10PlusPerFrameData (os valores do macOS)
    public var cryptorSubsampleAuxiliaryData: Data? {
        get { _cmDadoAnexo(_d["CryptorSubsampleAuxiliaryData"]) }
        set { _d["CryptorSubsampleAuxiliaryData"] = _cmAnexoDeDado(newValue) }
    }

    public var hdr10PlusPerFrameData: Data? {
        get { _cmDadoAnexo(_d["HDR10PlusPerFrameData"]) }
        set { _d["HDR10PlusPerFrameData"] = _cmAnexoDeDado(newValue) }
    }
}

extension CMSampleBuffer.TimingPerSample {
    public static func sequential(presentationTimeOfFirstSample: CMTime, uniformDuration: CMTime,
                                  decodeTimeOfFirstSample: CMTime = .invalid) -> CMSampleBuffer.TimingPerSample {
        .sequential(startingAt: CMSampleTimingInfo(duration: uniformDuration,
                                                   presentationTimeStamp: presentationTimeOfFirstSample,
                                                   decodeTimeStamp: decodeTimeOfFirstSample))
    }
}

// ---------------------------------------------------------------- blocos como Data

extension CMBlockBufferProtocol {
    public func dataBytes() throws -> Data {
        let n = endIndex - startIndex
        guard n > 0 else { return Data() }
        var d = Data(count: n)
        let st = d.withUnsafeMutableBytes { CMBlockBufferCopyDataBytes(owner, startIndex, n, $0.baseAddress!) }
        try _cmCheck(st)
        return d
    }
}

extension CMReadOnlyDataBlockBuffer {
    public init(_ data: Data) {
        var m = CMMutableDataBlockBuffer(count: data.count)
        if !data.isEmpty { data.withUnsafeBytes { m.replaceAll(with: $0) } }
        self.init(m)
    }
}

extension CMMutableDataBlockBuffer {
    public mutating func replaceAll(with bytes: some DataProtocol) {
        let a = Array(bytes)
        a.withUnsafeBytes { replaceAll(with: $0) }
    }

    public mutating func replaceSubrange(_ range: Range<Int>, with bytes: some DataProtocol) {
        let a = Array(bytes)
        a.withUnsafeBytes { replaceSubrange(range, with: $0) }
    }
}

extension CMReadOnlyDataBlockBuffer.BlockRegion: DataProtocol, ContiguousBytes {}
extension CMMutableDataBlockBuffer.BlockRegion: DataProtocol, ContiguousBytes {}
extension CMReadOnlyDataBlockBuffer: DataProtocol {}

// ---------------------------------------------------------------- CMSampleDataReference

public struct CMSampleDataReference: Sendable, Hashable, CMSampleBuffer.MultiSampleContent,
    CMSampleBuffer.ContentWithFormatDescription {
    public var containerLocation: URL
    public var byteOffset: Int

    public init(containerLocation: URL, byteOffset: Int) {
        self.containerLocation = containerLocation
        self.byteOffset = byteOffset
    }

    public static func == (a: CMSampleDataReference, b: CMSampleDataReference) -> Bool {
        a.containerLocation == b.containerLocation && a.byteOffset == b.byteOffset
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(containerLocation)
        hasher.combine(byteOffset)
    }
}

/// a referência de um sample buffer (anexos SampleReferenceURL e SampleReferenceByteOffset)
private func _cmReferencia(_ sb: CMSampleBuffer) -> CMSampleDataReference? {
    guard let u = CMGetAttachment(sb, kCMSampleBufferAttachmentKey_SampleReferenceURL, nil) as? NSURL else { return nil }
    let url = URL._unconditionallyBridgeFromObjectiveC(u)
    let o = (CMGetAttachment(sb, kCMSampleBufferAttachmentKey_SampleReferenceByteOffset, nil) as? NSNumber)?.intValue ?? 0
    return CMSampleDataReference(containerLocation: url, byteOffset: o)
}

private func _cmGravarReferencia(_ sb: CMSampleBuffer, _ r: CMSampleDataReference) {
    CMSetAttachment(sb, kCMSampleBufferAttachmentKey_SampleReferenceURL, r.containerLocation._bridgeToObjectiveC(), 1)
    CMSetAttachment(sb, kCMSampleBufferAttachmentKey_SampleReferenceByteOffset, NSNumber(value: r.byteOffset), 1)
}

extension CMReadySampleBuffer where Content == CMSampleDataReference {
    public init(unsafeSampleDataReferenceBuffer unsafeBuffer: sending CMSampleBuffer) {
        precondition(unsafeBuffer.contentType == .sampleReference,
                     "CMReadySampleBuffer: o sample buffer não é uma referência de dados")
        self.init(_sb: unsafeBuffer)
    }

    public init(sampleDataReference content: Content, formatDescription: CMFormatDescription,
                sampleProperties: CMSampleBuffer.SamplePropertiesCollection) {
        let sb = _cmAmostraPronta(nil, formatDescription, sampleProperties)
        _cmGravarReferencia(sb, content)
        self.init(_sb: sb)
    }

    public var content: CMSampleDataReference {
        get {
            guard let r = _cmReferencia(_sb) else { preconditionFailure("CMReadySampleBuffer: sem referência de dados") }
            return r
        }
        set {
            let sb = _cmRefeito(_sb, formato: CMSampleBufferGetFormatDescription(_sb), propriedades: _cmPropriedades(_sb))
            _cmGravarReferencia(sb, newValue)
            _sb = sb
        }
    }
}

// ---------------------------------------------------------------- CMTaggedDynamicBuffer

public struct CMTaggedDynamicBuffer: Sendable {
    public enum Content: Sendable {
        case pixelBuffer(CVReadOnlyPixelBuffer)
        case pixelSampleBuffer(CMReadySampleBuffer<CVReadOnlyPixelBuffer>)
        case dataSampleBuffer(CMReadySampleBuffer<CMReadOnlyDataBlockBuffer>)
    }

    public var tags: [CMTag]
    public var content: CMTaggedDynamicBuffer.Content

    public init(tags: [CMTag], content: CMTaggedDynamicBuffer.Content) {
        self.tags = tags
        self.content = content
    }

    public init(tags: [CMTag], content: CVReadOnlyPixelBuffer) { self.init(tags: tags, content: .pixelBuffer(content)) }

    public init(tags: [CMTag], content: CMReadySampleBuffer<CVReadOnlyPixelBuffer>) {
        self.init(tags: tags, content: .pixelSampleBuffer(content))
    }

    public init(tags: [CMTag], content: CMReadySampleBuffer<CMReadOnlyDataBlockBuffer>) {
        self.init(tags: tags, content: .dataSampleBuffer(content))
    }
}

extension CMTaggedDynamicBuffer {
    public init(unsafeBuffer: sending CMTaggedBuffer) {
        switch unsafeBuffer.buffer {
        case .pixelBuffer(let p):
            self.init(tags: unsafeBuffer.tags, content: .pixelBuffer(CVReadOnlyPixelBuffer(unsafeBuffer: p)))
        case .sampleBuffer(let s):
            if CMSampleBufferGetImageBuffer(s) != nil {
                self.init(tags: unsafeBuffer.tags, content: .pixelSampleBuffer(CMReadySampleBuffer(_sb: s)))
            } else {
                self.init(tags: unsafeBuffer.tags, content: .dataSampleBuffer(CMReadySampleBuffer(_sb: s)))
            }
        }
    }

    public func withUnsafeTaggedBuffer<R>(_ body: (CMTaggedBuffer) throws -> sending R) rethrows -> sending R {
        try body(_taggedBuffer)
    }

    internal var _taggedBuffer: CMTaggedBuffer {
        switch content {
        case .pixelBuffer(let p): return CMTaggedBuffer(tags: tags, pixelBuffer: p.withUnsafeBuffer { $0 })
        case .pixelSampleBuffer(let s): return CMTaggedBuffer(tags: tags, sampleBuffer: s._sb)
        case .dataSampleBuffer(let s): return CMTaggedBuffer(tags: tags, sampleBuffer: s._sb)
        }
    }
}

extension Array: CMSampleBuffer.Content, CMSampleBuffer.ContentWithFormatDescription
    where Element == CMTaggedDynamicBuffer {}

/// um sample buffer de grupo de buffers etiquetados (com a descrição do grupo quando não vier uma)
private func _cmAmostraEtiquetada(_ bufs: [CMTaggedDynamicBuffer], _ formato: CMFormatDescription?, _ pts: CMTime,
                                  _ dur: CMTime) -> CMSampleBuffer {
    guard let g = _cmGrupo(bufs.map(\._taggedBuffer)) else {
        preconditionFailure("CMReadySampleBuffer(taggedBuffers:): não deu para montar o CMTaggedBufferGroup")
    }
    var fd = formato
    if fd == nil { _ = CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroup(nil, g, &fd) }
    guard let fd else { preconditionFailure("CMReadySampleBuffer(taggedBuffers:): sem descrição do grupo") }
    var out: CMSampleBuffer?
    let st = CMSampleBufferCreateForTaggedBufferGroup(nil, g, pts, dur, fd, &out)
    guard st == 0, let out else { preconditionFailure("CMReadySampleBuffer(taggedBuffers:): OSStatus \(st)") }
    return out
}

/// os anexos da primeira amostra (o sample buffer de uma amostra só: pixel ou grupo)
private func _cmAnexosUnicos(_ sb: CMSampleBuffer) -> CMSampleBuffer.SampleAttachments {
    let p = _cmPropriedades(sb)
    return p.isEmpty ? CMSampleBuffer.SampleAttachments() : p[0].attachments
}

private func _cmGravarAnexosUnicos(_ sb: CMSampleBuffer, _ a: CMSampleBuffer.SampleAttachments) {
    _cmGravarAnexos(sb, [a])
}

extension CMReadySampleBuffer where Content == [CMTaggedDynamicBuffer] {
    public init(unsafeWithTaggedBuffers unsafeBuffer: sending CMSampleBuffer) {
        precondition(unsafeBuffer.contentType == .taggedBuffers,
                     "CMReadySampleBuffer: o sample buffer não tem buffers etiquetados")
        self.init(_sb: unsafeBuffer)
    }

    public init?(_ other: CMReadySampleBuffer<CMSampleBuffer.DynamicContent>) {
        guard other._sb.contentType == .taggedBuffers else { return nil }
        self.init(_sb: other._sb)
    }

    public init(taggedBuffers content: Content, formatDescription: CMTaggedBufferGroupFormatDescription? = nil,
                presentationTimeStamp: CMTime, duration: CMTime = .invalid) {
        self.init(_sb: _cmAmostraEtiquetada(content, formatDescription, presentationTimeStamp, duration))
    }

    private mutating func _refazer(_ c: [CMTaggedDynamicBuffer], _ pts: CMTime, _ dur: CMTime) {
        let anexos = _cmAnexosUnicos(_sb)
        let sb = _cmAmostraEtiquetada(c, nil, pts, dur)
        _cmGravarAnexosUnicos(sb, anexos)
        _sb = sb
    }

    public var content: [CMTaggedDynamicBuffer] {
        get {
            guard let g = CMSampleBufferGetTaggedBufferGroup(_sb) else { return [] }
            return _cmTaggedBuffers(g).map { CMTaggedDynamicBuffer(unsafeBuffer: $0) }
        }
        set { _refazer(newValue, presentationTimeStamp, duration) }
    }

    public var presentationTimeStamp: CMTime {
        get { CMSampleBufferGetPresentationTimeStamp(_sb) }
        set { _refazer(content, newValue, duration) }
    }

    public var duration: CMTime {
        get { CMSampleBufferGetDuration(_sb) }
        set { _refazer(content, presentationTimeStamp, newValue) }
    }

    public var sampleAttachments: CMSampleBuffer.SampleAttachments {
        get { _cmAnexosUnicos(_sb) }
        set { _cmGravarAnexosUnicos(_sb, newValue) }
    }
}

// ---------------------------------------------------------------- CVReadOnlyPixelBuffer

extension CVReadOnlyPixelBuffer: CMSampleBuffer.ContentWithFormatDescription {}

/// um sample buffer pronto com o pixel buffer, a descrição (a do próprio buffer quando não vier uma) e o tempo
private func _cmAmostraDePixel(_ p: CVPixelBuffer, _ formato: CMFormatDescription?, _ pts: CMTime,
                               _ dur: CMTime) -> CMSampleBuffer {
    var fd = formato
    if fd == nil { _ = CMVideoFormatDescriptionCreateForImageBuffer(nil, p, &fd) }
    guard let fd else { preconditionFailure("CMReadySampleBuffer(pixelBuffer:): sem descrição do pixel buffer") }
    var t = CMSampleTimingInfo(duration: dur, presentationTimeStamp: pts, decodeTimeStamp: .invalid)
    var out: CMSampleBuffer?
    let st = CMSampleBufferCreateReadyWithImageBuffer(nil, p, fd, &t, &out)
    guard st == 0, let out else { preconditionFailure("CMReadySampleBuffer(pixelBuffer:): OSStatus \(st)") }
    return out
}

extension CMReadySampleBuffer where Content == CVReadOnlyPixelBuffer {
    public init(unsafeWithPixelBuffer unsafeBuffer: sending CMSampleBuffer) {
        precondition(unsafeBuffer.contentType == .pixelBuffer, "CMReadySampleBuffer: o sample buffer não tem pixel buffer")
        self.init(_sb: unsafeBuffer)
    }

    public init?(_ other: CMReadySampleBuffer<CMSampleBuffer.DynamicContent>) {
        guard other._sb.contentType == .pixelBuffer else { return nil }
        self.init(_sb: other._sb)
    }

    public init(pixelBuffer content: Content, formatDescription: CMVideoFormatDescription? = nil,
                presentationTimeStamp: CMTime, duration: CMTime = .invalid) {
        self.init(_sb: content.withUnsafeBuffer { _cmAmostraDePixel($0, formatDescription, presentationTimeStamp, duration) })
    }

    private mutating func _refazer(_ p: CVPixelBuffer, _ fd: CMFormatDescription?, _ pts: CMTime, _ dur: CMTime) {
        let anexos = _cmAnexosUnicos(_sb)
        let sb = _cmAmostraDePixel(p, fd, pts, dur)
        _cmGravarAnexosUnicos(sb, anexos)
        _sb = sb
    }

    public var content: CVReadOnlyPixelBuffer {
        get {
            guard let p = CMSampleBufferGetImageBuffer(_sb) else { preconditionFailure("CMReadySampleBuffer: sem pixel buffer") }
            return CVReadOnlyPixelBuffer(unsafeBuffer: p)
        }
        set {
            // outro pixel buffer pode ter outro formato: a descrição vem do novo buffer
            newValue.withUnsafeBuffer { _refazer($0, nil, presentationTimeStamp, duration) }
        }
    }

    public var presentationTimeStamp: CMTime {
        get { CMSampleBufferGetPresentationTimeStamp(_sb) }
        set {
            guard let p = CMSampleBufferGetImageBuffer(_sb) else { return }
            _refazer(p, CMSampleBufferGetFormatDescription(_sb), newValue, duration)
        }
    }

    public var duration: CMTime {
        get { CMSampleBufferGetDuration(_sb) }
        set {
            guard let p = CMSampleBufferGetImageBuffer(_sb) else { return }
            _refazer(p, CMSampleBufferGetFormatDescription(_sb), presentationTimeStamp, newValue)
        }
    }

    public var sampleAttachments: CMSampleBuffer.SampleAttachments {
        get { _cmAnexosUnicos(_sb) }
        set { _cmGravarAnexosUnicos(_sb, newValue) }
    }
}

// ---------------------------------------------------------------- DynamicContent

extension CMSampleBuffer {
    public enum DynamicContent: Sendable, CMSampleBuffer.MultiSampleContent {
        case markerOnly
        case sampleReference(CMSampleDataReference)
        case dataBuffer(CMReadOnlyDataBlockBuffer)
        case pixelBuffer(CVReadOnlyPixelBuffer)
        case taggedBuffers([CMTaggedDynamicBuffer])
    }
}

extension CMReadySampleBuffer where Content == CMSampleBuffer.DynamicContent {
    public init(unsafeBuffer: sending CMSampleBuffer) { self.init(_sb: unsafeBuffer) }

    public init(_ other: CMReadySampleBuffer<some CMSampleBuffer.Content>) { self.init(_sb: other._sb) }

    public var content: CMSampleBuffer.DynamicContent {
        get {
            switch _sb.contentType {
            case .markerOnly: return .markerOnly
            case .sampleReference:
                guard let r = _cmReferencia(_sb) else { return .markerOnly }
                return .sampleReference(r)
            case .dataBuffer:
                guard let bb = CMSampleBufferGetDataBuffer(_sb) else { return .markerOnly }
                return .dataBuffer(CMReadOnlyDataBlockBuffer(unsafeBlockBuffer: bb))
            case .pixelBuffer:
                guard let p = CMSampleBufferGetImageBuffer(_sb) else { return .markerOnly }
                return .pixelBuffer(CVReadOnlyPixelBuffer(unsafeBuffer: p))
            case .taggedBuffers:
                guard let g = CMSampleBufferGetTaggedBufferGroup(_sb) else { return .markerOnly }
                return .taggedBuffers(_cmTaggedBuffers(g).map { CMTaggedDynamicBuffer(unsafeBuffer: $0) })
            }
        }
        set {
            let pts = CMSampleBufferGetPresentationTimeStamp(_sb)
            let dur = CMSampleBufferGetDuration(_sb)
            let fd = CMSampleBufferGetFormatDescription(_sb)
            let props = _cmPropriedades(_sb)
            switch newValue {
            case .markerOnly:
                _sb = _cmMarcador(pts, dur)
            case .sampleReference(let r):
                let sb = _cmAmostraPronta(nil, fd, props)
                _cmGravarReferencia(sb, r)
                _sb = sb
            case .dataBuffer(let d):
                _sb = _cmAmostraPronta(d.withUnsafeBlockBuffer { $0 }, fd, props)
            case .pixelBuffer(let p):
                let anexos = _cmAnexosUnicos(_sb)
                let sb = p.withUnsafeBuffer { _cmAmostraDePixel($0, nil, pts, dur) }
                _cmGravarAnexosUnicos(sb, anexos)
                _sb = sb
            case .taggedBuffers(let t):
                let anexos = _cmAnexosUnicos(_sb)
                let sb = _cmAmostraEtiquetada(t, nil, pts, dur)
                _cmGravarAnexosUnicos(sb, anexos)
                _sb = sb
            }
        }
    }
}

extension CMReadySampleBuffer where Content == Never {
    public init?(_ other: CMReadySampleBuffer<CMSampleBuffer.DynamicContent>) {
        guard other._sb.contentType == .markerOnly else { return nil }
        self.init(_sb: other._sb)
    }
}

extension CMReadySampleBuffer where Content == CMReadOnlyDataBlockBuffer {
    public init?(_ other: CMReadySampleBuffer<CMSampleBuffer.DynamicContent>) {
        guard other._sb.contentType == .dataBuffer else { return nil }
        self.init(_sb: other._sb)
    }
}

extension Array where Element == CMTaggedDynamicBuffer {
    public func withUnsafeTaggedBuffers<R: ~Copyable>(_ body: ([CMTaggedBuffer]) throws -> sending R) rethrows
        -> sending R {
        try body(map(\._taggedBuffer))
    }
}

extension _CMFormatDescriptionInitTrampoline {
    public init(taggedBuffers: [CMTaggedDynamicBuffer], extensions: CMFormatDescription.Extensions? = nil) {
        self.init(taggedBuffers: taggedBuffers.map(\._taggedBuffer), extensions: extensions)
    }
}
