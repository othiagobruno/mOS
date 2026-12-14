// mOS — overlay Swift do CMSampleBuffer clássico (onda 8 da cobertura do SDK): os inits de
// _CMSampleBufferInitTrampoline, Flags, os acessos (buffers, tempos, tamanhos, prontidão, áudio), os anexos por
// amostra (PerSampleAttachmentsDictionary, SampleAttachmentsArray), SingleSampleBuffers, AttachmentKey,
// NotificationKey, CMTaggedBuffer e o Equatable de CMSampleTimingInfo, com as assinaturas do .swiftinterface da Apple.
// Por baixo, as funções CMSampleBuffer*/CMTaggedBufferGroup* do libSystem (cm_amostra.c, openbot_cm.c, cm_tag.c),
// declaradas em include/CoreMedia_onda8.h. Sem o Foundation, os NSError de CMSampleBuffer.Error e os
// NSNotification.Name (dataBecameReady/dataFailed) ficam de fora; os erros saem como OSStatus.
import CoreFoundation
import CoreAudio

// os códigos de CMSampleBuffer.h
internal let _cmSampleBufferAllocationFailed: Int32 = -12730
internal let _cmSampleBufferRequiredParameterMissing: Int32 = -12731
internal let _cmSampleBufferArrayTooSmall: Int32 = -12737
internal let _cmParamErr: Int32 = -50

// ---------------------------------------------------------------- CMSampleTimingInfo

extension CMSampleTimingInfo: @unchecked Sendable, Equatable {
    public static func == (lhs: CMSampleTimingInfo, rhs: CMSampleTimingInfo) -> Bool {
        lhs.duration == rhs.duration && lhs.decodeTimeStamp == rhs.decodeTimeStamp
            && lhs.presentationTimeStamp == rhs.presentationTimeStamp
    }

    public static func != (lhs: CMSampleTimingInfo, rhs: CMSampleTimingInfo) -> Bool { !(lhs == rhs) }
}

// ---------------------------------------------------------------- CMTaggedBuffer

public struct CMTaggedBuffer: CustomStringConvertible {
    public enum Buffer {
        case sampleBuffer(CMSampleBuffer)
        case pixelBuffer(CVPixelBuffer)
    }

    public let tags: [CMTag]
    public let buffer: CMTaggedBuffer.Buffer

    public init(tags: [CMTag], buffer: CMTaggedBuffer.Buffer) {
        self.tags = tags
        self.buffer = buffer
    }

    public init(tags: [CMTag], sampleBuffer: CMSampleBuffer) {
        self.init(tags: tags, buffer: .sampleBuffer(sampleBuffer))
    }

    public init(tags: [CMTag], pixelBuffer: CVPixelBuffer) {
        self.init(tags: tags, buffer: .pixelBuffer(pixelBuffer))
    }

    public var description: String {
        let t = tags.map(\.description).joined(separator: ", ")
        switch buffer {
        case .sampleBuffer: return "CMTaggedBuffer(tags: [\(t)], sampleBuffer)"
        case .pixelBuffer: return "CMTaggedBuffer(tags: [\(t)], pixelBuffer)"
        }
    }

    internal var _objeto: AnyObject {
        switch buffer {
        case .sampleBuffer(let s): return s
        case .pixelBuffer(let p): return p
        }
    }
}

/// o CMTaggedBufferGroup de uma lista de CMTaggedBuffer
internal func _cmGrupo(_ bufs: [CMTaggedBuffer]) -> CMTaggedBufferGroup? {
    var colecoes: [AnyObject] = []
    for b in bufs {
        guard let c = _cmTagCollection(b.tags) else { return nil }
        colecoes.append(c)
    }
    var g: CMTaggedBufferGroup?
    let st = CMTaggedBufferGroupCreate(nil, _cmArray(colecoes), _cmArray(bufs.map(\._objeto)), &g)
    return st == 0 ? g : nil
}

/// a lista de CMTaggedBuffer de um CMTaggedBufferGroup
internal func _cmTaggedBuffers(_ g: CMTaggedBufferGroup) -> [CMTaggedBuffer] {
    var r: [CMTaggedBuffer] = []
    for i in 0..<CMTaggedBufferGroupGetCount(g) {
        let tags = CMTaggedBufferGroupGetTagCollectionAtIndex(g, i).map(_cmTags) ?? []
        if let p = CMTaggedBufferGroupGetCVPixelBufferAtIndex(g, i) {
            r.append(CMTaggedBuffer(tags: tags, pixelBuffer: p))
        } else if let s = CMTaggedBufferGroupGetCMSampleBufferAtIndex(g, i) {
            r.append(CMTaggedBuffer(tags: tags, sampleBuffer: s))
        }
    }
    return r
}

extension _CMFormatDescriptionInitTrampoline {
    public init(taggedBuffers: [CMTaggedBuffer]) {
        self.init(taggedBuffers: taggedBuffers, extensions: nil)
    }

    public init(taggedBuffers: [CMTaggedBuffer], extensions: CMFormatDescription.Extensions?) {
        guard let g = _cmGrupo(taggedBuffers) else {
            preconditionFailure("CMFormatDescription(taggedBuffers:): não deu para montar o CMTaggedBufferGroup")
        }
        var f: CMFormatDescription?
        let st = CMTaggedBufferGroupFormatDescriptionCreateForTaggedBufferGroupWithExtensions(nil, g,
                                                                                              extensions?._dictionary, &f)
        guard st == 0, let f else {
            preconditionFailure("CMFormatDescription(taggedBuffers:): OSStatus \(st)")
        }
        self.init(referencing: f)
    }
}

extension CMFormatDescription {
    public func matchesTaggedBufferGroup(_ taggedBuffers: [CMTaggedBuffer]) -> Bool {
        guard let g = _cmGrupo(taggedBuffers) else { return false }
        return CMTaggedBufferGroupFormatDescriptionMatchesTaggedBufferGroup(self, g)
    }
}

// ---------------------------------------------------------------- inits

public protocol _CMSampleBufferInitTrampoline: _CMInitTrampoline where Self.T == CMSampleBuffer {}

internal func _cmAmostra(_ corpo: (UnsafeMutablePointer<CMSampleBuffer?>) -> OSStatus) throws -> CMSampleBuffer {
    var out: CMSampleBuffer?
    try _cmCheck(corpo(&out))
    guard let out else { throw _CMOSStatusError(status: _cmSampleBufferAllocationFailed) }
    return out
}

extension _CMSampleBufferInitTrampoline {
    public init(dataBuffer: CMBlockBuffer?, formatDescription: CMFormatDescription?, numSamples: CMItemCount,
                sampleTimings: [CMSampleTimingInfo], sampleSizes: [Int]) throws {
        let s = try sampleTimings.withUnsafeBufferPointer { t in
            try sampleSizes.withUnsafeBufferPointer { z in
                try _cmAmostra {
                    CMSampleBufferCreateReady(nil, dataBuffer, formatDescription, numSamples, t.count, t.baseAddress,
                                              z.count, z.baseAddress, $0)
                }
            }
        }
        self.init(referencing: s)
    }

    public init(dataBuffer: CMBlockBuffer?, dataReady: Bool = false, formatDescription: CMFormatDescription?,
                numSamples: CMItemCount, sampleTimings: [CMSampleTimingInfo], sampleSizes: [Int],
                makeDataReadyHandler: @escaping CMSampleBufferMakeDataReadyHandler) throws {
        let s = try sampleTimings.withUnsafeBufferPointer { t in
            try sampleSizes.withUnsafeBufferPointer { z in
                try _cmAmostra {
                    CMSampleBufferCreateWithMakeDataReadyHandler(nil, dataBuffer, dataReady, formatDescription,
                                                                 numSamples, t.count, t.baseAddress, z.count,
                                                                 z.baseAddress, $0, makeDataReadyHandler)
                }
            }
        }
        self.init(referencing: s)
    }

    public init(dataBuffer: CMBlockBuffer?, formatDescription: CMFormatDescription, numSamples: CMItemCount,
                presentationTimeStamp: CMTime, packetDescriptions: [AudioStreamPacketDescription]) throws {
        guard let dataBuffer else { throw _CMOSStatusError(status: _cmSampleBufferRequiredParameterMissing) }
        let s = try packetDescriptions.withUnsafeBufferPointer { p in
            try _cmAmostra {
                CMAudioSampleBufferCreateReadyWithPacketDescriptions(nil, dataBuffer, formatDescription, numSamples,
                                                                     presentationTimeStamp,
                                                                     p.isEmpty ? nil : p.baseAddress, $0)
            }
        }
        self.init(referencing: s)
    }

    public init(dataBuffer: CMBlockBuffer?, dataReady: Bool = false, formatDescription: CMFormatDescription,
                numSamples: CMItemCount, presentationTimeStamp: CMTime,
                packetDescriptions: [AudioStreamPacketDescription],
                makeDataReadyHandler: @escaping CMSampleBufferMakeDataReadyHandler) throws {
        let s = try packetDescriptions.withUnsafeBufferPointer { p in
            try _cmAmostra {
                CMAudioSampleBufferCreateWithPacketDescriptionsAndMakeDataReadyHandler(
                    nil, dataBuffer, dataReady, formatDescription, numSamples, presentationTimeStamp,
                    p.isEmpty ? nil : p.baseAddress, $0, makeDataReadyHandler)
            }
        }
        self.init(referencing: s)
    }

    public init(imageBuffer: CVImageBuffer, formatDescription: CMVideoFormatDescription,
                sampleTiming: CMSampleTimingInfo) throws {
        var t = sampleTiming
        let s = try _cmAmostra { CMSampleBufferCreateReadyWithImageBuffer(nil, imageBuffer, formatDescription, &t, $0) }
        self.init(referencing: s)
    }

    public init(taggedBuffers: [CMTaggedBuffer], presentationTimeStamp: CMTime, duration: CMTime,
                formatDescription: CMTaggedBufferGroupFormatDescription) {
        guard let g = _cmGrupo(taggedBuffers) else {
            preconditionFailure("CMSampleBuffer(taggedBuffers:): não deu para montar o CMTaggedBufferGroup")
        }
        var out: CMSampleBuffer?
        let st = CMSampleBufferCreateForTaggedBufferGroup(nil, g, presentationTimeStamp, duration, formatDescription,
                                                          &out)
        guard st == 0, let out else {
            preconditionFailure("CMSampleBuffer(taggedBuffers:): OSStatus \(st)")
        }
        self.init(referencing: out)
    }

    public init(imageBuffer: CVImageBuffer, dataReady: Bool = false, formatDescription: CMVideoFormatDescription,
                sampleTiming: CMSampleTimingInfo,
                makeDataReadyHandler: @escaping CMSampleBufferMakeDataReadyHandler) throws {
        var t = sampleTiming
        let s = try _cmAmostra {
            CMSampleBufferCreateForImageBufferWithMakeDataReadyHandler(nil, imageBuffer, dataReady, formatDescription,
                                                                       &t, $0, makeDataReadyHandler)
        }
        self.init(referencing: s)
    }

    public init(copying sampleBuffer: CMSampleBuffer) throws {
        self.init(referencing: try _cmAmostra { CMSampleBufferCreateCopy(nil, sampleBuffer, $0) })
    }

    public init(copying sampleBuffer: CMSampleBuffer, withNewTiming sampleTimings: [CMSampleTimingInfo]) throws {
        let s = try sampleTimings.withUnsafeBufferPointer { t in
            try _cmAmostra {
                CMSampleBufferCreateCopyWithNewTiming(nil, sampleBuffer, t.count, t.baseAddress, $0)
            }
        }
        self.init(referencing: s)
    }

    public init(copying sampleBuffer: CMSampleBuffer, forRange range: Range<Int>) throws {
        let s = try _cmAmostra {
            CMSampleBufferCopySampleBufferForRange(nil, sampleBuffer, CFRange(location: range.lowerBound,
                                                                               length: range.count), $0)
        }
        self.init(referencing: s)
    }
}

extension CMSampleBuffer: _CMSampleBufferInitTrampoline {
    public typealias T = CMSampleBuffer
}

// ---------------------------------------------------------------- membros

extension CMSampleBuffer {
    public struct Flags: OptionSet, Sendable {
        public let rawValue: UInt32
        public init(rawValue: UInt32) { self.rawValue = rawValue }
        public static let audioBufferListAssure16ByteAlignment =
            Flags(rawValue: UInt32(kCMSampleBufferFlag_AudioBufferList_Assure16ByteAlignment))
        public typealias ArrayLiteralElement = Flags
        public typealias Element = Flags
        public typealias RawValue = UInt32
    }

    public enum DataReadiness: Hashable, Sendable {
        case notReady
        case ready
        case failed(OSStatus)
    }

    public static var typeID: CFTypeID { CMSampleBufferGetTypeID() }

    public func setDataBuffer(_ dataBuffer: CMBlockBuffer) throws {
        try _cmCheck(CMSampleBufferSetDataBuffer(self, dataBuffer))
    }

    public var dataBuffer: CMBlockBuffer? { CMSampleBufferGetDataBuffer(self) }

    public var imageBuffer: CVImageBuffer? { CMSampleBufferGetImageBuffer(self) }

    public var taggedBuffers: [CMTaggedBuffer]? {
        CMSampleBufferGetTaggedBufferGroup(self).map(_cmTaggedBuffers)
    }

    public func setDataBuffer(fromAudioBufferList bufferList: UnsafePointer<AudioBufferList>,
                              blockBufferMemoryAllocator: CFAllocator? = kCFAllocatorDefault,
                              flags: CMSampleBuffer.Flags = []) throws {
        try _cmCheck(CMSampleBufferSetDataBufferFromAudioBufferList(self, nil, blockBufferMemoryAllocator,
                                                                    flags.rawValue, bufferList))
    }

    public func withAudioBufferList<R>(blockBufferMemoryAllocator: CFAllocator? = kCFAllocatorDefault,
                                       flags: CMSampleBuffer.Flags = [],
                                       body: (UnsafeMutableAudioBufferListPointer, CMBlockBuffer) throws -> R)
        throws -> R {
        var preciso = 0
        try _cmCheck(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(self, &preciso, nil, 0, nil,
                                                                             blockBufferMemoryAllocator,
                                                                             flags.rawValue, nil))
        let n = Swift.max(preciso, MemoryLayout<AudioBufferList>.size)
        let mem = UnsafeMutableRawPointer.allocate(byteCount: n, alignment: 16)
        defer { mem.deallocate() }
        let lista = mem.bindMemory(to: AudioBufferList.self, capacity: 1)
        var bloco: CMBlockBuffer?
        try _cmCheck(CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(self, nil, lista, n, nil,
                                                                             blockBufferMemoryAllocator,
                                                                             flags.rawValue, &bloco))
        guard let bloco else { throw _CMOSStatusError(status: _cmSampleBufferAllocationFailed) }
        return try body(UnsafeMutableAudioBufferListPointer(lista), bloco)
    }

    public func audioStreamPacketDescriptions() throws -> [AudioStreamPacketDescription] {
        try withUnsafeAudioStreamPacketDescriptions { Array($0) }
    }

    public func withUnsafeAudioStreamPacketDescriptions<R>(
        _ body: (UnsafeBufferPointer<AudioStreamPacketDescription>) throws -> R) throws -> R {
        var p: UnsafePointer<AudioStreamPacketDescription>?
        var tam = 0
        try _cmCheck(CMSampleBufferGetAudioStreamPacketDescriptionsPtr(self, &p, &tam))
        let n = tam / MemoryLayout<AudioStreamPacketDescription>.stride
        return try body(UnsafeBufferPointer(start: n == 0 ? nil : p, count: n))
    }

    public func copyPCMData(fromRange range: Range<Int>, into bufferList: UnsafeMutablePointer<AudioBufferList>) throws {
        guard let ini = Int32(exactly: range.lowerBound), let n = Int32(exactly: range.count) else {
            throw _CMOSStatusError(status: _cmParamErr)
        }
        try _cmCheck(CMSampleBufferCopyPCMDataIntoAudioBufferList(self, ini, n, bufferList))
    }

    public var dataReadiness: CMSampleBuffer.DataReadiness {
        if CMSampleBufferDataIsReady(self) { return .ready }
        var st: OSStatus = 0
        if CMSampleBufferHasDataFailed(self, &st) { return .failed(st) }
        return .notReady
    }

    /// .ready marca os dados como prontos e .failed(status) como falhos; voltar a .notReady não existe na API C
    /// (CMSampleBufferSetDataReady/SetDataFailed), então é um parâmetro inválido (paramErr)
    public func setDataReadiness(_ newValue: CMSampleBuffer.DataReadiness) throws {
        switch newValue {
        case .ready: try _cmCheck(CMSampleBufferSetDataReady(self))
        case .failed(let st): try _cmCheck(CMSampleBufferSetDataFailed(self, st))
        case .notReady: throw _CMOSStatusError(status: _cmParamErr)
        }
    }

    public func makeDataReady() throws {
        try _cmCheck(CMSampleBufferMakeDataReady(self))
    }

    public func trackDataReadiness(_ sampleBufferToTrack: CMSampleBuffer) throws {
        try _cmCheck(CMSampleBufferTrackDataReadiness(self, sampleBufferToTrack))
    }

    public func invalidate() throws {
        try _cmCheck(CMSampleBufferInvalidate(self))
    }

    /// o erro que `body` lançar não tem para onde ir (o handler C não devolve nada) e é descartado
    public func setInvalidateHandler(_ body: @escaping (CMSampleBuffer) throws -> Void) throws {
        try _cmCheck(CMSampleBufferSetInvalidateHandler(self) { sb in try? body(sb) })
    }

    public var isValid: Bool { CMSampleBufferIsValid(self) }
    public var numSamples: Int { CMSampleBufferGetNumSamples(self) }
    public var duration: CMTime { CMSampleBufferGetDuration(self) }
    public var presentationTimeStamp: CMTime { CMSampleBufferGetPresentationTimeStamp(self) }
    public var decodeTimeStamp: CMTime { CMSampleBufferGetDecodeTimeStamp(self) }
    public var outputDuration: CMTime { CMSampleBufferGetOutputDuration(self) }
    public var outputPresentationTimeStamp: CMTime { CMSampleBufferGetOutputPresentationTimeStamp(self) }

    public func setOutputPresentationTimeStamp(_ pts: CMTime) throws {
        try _cmCheck(CMSampleBufferSetOutputPresentationTimeStamp(self, pts))
    }

    public var outputDecodeTimeStamp: CMTime { CMSampleBufferGetOutputDecodeTimeStamp(self) }

    internal func _tempos(_ f: (CMSampleBuffer, CMItemCount, UnsafeMutablePointer<CMSampleTimingInfo>?,
                                UnsafeMutablePointer<CMItemCount>?) -> OSStatus) throws -> [CMSampleTimingInfo] {
        var n: CMItemCount = 0
        try _cmCheck(f(self, 0, nil, &n))
        if n == 0 { return [] }
        var r = [CMSampleTimingInfo](repeating: CMSampleTimingInfo(duration: .invalid, presentationTimeStamp: .invalid,
                                                                    decodeTimeStamp: .invalid), count: n)
        var m: CMItemCount = 0
        try r.withUnsafeMutableBufferPointer { try _cmCheck(f(self, n, $0.baseAddress, &m)) }
        return Array(r.prefix(m))
    }

    public func sampleTimingInfos() throws -> [CMSampleTimingInfo] {
        try _tempos(CMSampleBufferGetSampleTimingInfoArray)
    }

    public func outputSampleTimingInfos() throws -> [CMSampleTimingInfo] {
        try _tempos(CMSampleBufferGetOutputSampleTimingInfoArray)
    }

    public func sampleTimingInfo(at sampleIndex: CMItemIndex) throws -> CMSampleTimingInfo {
        var t = CMSampleTimingInfo(duration: .invalid, presentationTimeStamp: .invalid, decodeTimeStamp: .invalid)
        try _cmCheck(CMSampleBufferGetSampleTimingInfo(self, sampleIndex, &t))
        return t
    }

    public func sampleSizes() throws -> [Int] {
        var n: CMItemCount = 0
        try _cmCheck(CMSampleBufferGetSampleSizeArray(self, 0, nil, &n))
        if n == 0 { return [] }
        var r = [Int](repeating: 0, count: n)
        var m: CMItemCount = 0
        try r.withUnsafeMutableBufferPointer { try _cmCheck(CMSampleBufferGetSampleSizeArray(self, n, $0.baseAddress, &m)) }
        return Array(r.prefix(m))
    }

    public func sampleSize(at sampleIndex: Int) -> Int { CMSampleBufferGetSampleSize(self, sampleIndex) }

    public var totalSampleSize: Int { CMSampleBufferGetTotalSampleSize(self) }

    public var formatDescription: CMFormatDescription? { CMSampleBufferGetFormatDescription(self) }

    // ------------------------------------------------ anexos por amostra

    public struct PerSampleAttachmentsDictionary: Sequence, @unchecked Sendable {
        internal let _dict: CFMutableDictionary

        public struct Key: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
            public typealias _ObjectiveCType = CFString
            public typealias RawValue = CFString
            public var rawValue: CFString
            public init(rawValue: CFString) { self.rawValue = rawValue }
            public static let notSync = Key(rawValue: kCMSampleAttachmentKey_NotSync)
            public static let partialSync = Key(rawValue: kCMSampleAttachmentKey_PartialSync)
            public static let hasRedundantCoding = Key(rawValue: kCMSampleAttachmentKey_HasRedundantCoding)
            public static let isDependedOnByOthers = Key(rawValue: kCMSampleAttachmentKey_IsDependedOnByOthers)
            public static let dependsOnOthers = Key(rawValue: kCMSampleAttachmentKey_DependsOnOthers)
            public static let earlierDisplayTimesAllowed = Key(rawValue: kCMSampleAttachmentKey_EarlierDisplayTimesAllowed)
            public static let displayImmediately = Key(rawValue: kCMSampleAttachmentKey_DisplayImmediately)
            public static let doNotDisplay = Key(rawValue: kCMSampleAttachmentKey_DoNotDisplay)
            public static let hevcTemporalLevelInfo = Key(rawValue: kCMSampleAttachmentKey_HEVCTemporalLevelInfo)
            public static let hevcTemporalSubLayerAccess = Key(rawValue: kCMSampleAttachmentKey_HEVCTemporalSubLayerAccess)
            public static let hevcStepwiseTemporalSubLayerAccess =
                Key(rawValue: kCMSampleAttachmentKey_HEVCStepwiseTemporalSubLayerAccess)
            public static let hevcSyncSampleNALUnitType = Key(rawValue: kCMSampleAttachmentKey_HEVCSyncSampleNALUnitType)
            public static let audioIndependentSampleDecoderRefreshCount =
                Key(rawValue: kCMSampleAttachmentKey_AudioIndependentSampleDecoderRefreshCount)
        }

        public typealias Element = (key: CMSampleBuffer.PerSampleAttachmentsDictionary.Key, value: Any)

        public struct Iterator: IteratorProtocol, @unchecked Sendable {
            internal let _pares: [(CFString, AnyObject)]
            internal var _i = 0
            internal init(_ pares: [(CFString, AnyObject)]) { _pares = pares }

            public mutating func next() -> (key: CMSampleBuffer.PerSampleAttachmentsDictionary.Key, value: Any)? {
                guard _i < _pares.count else { return nil }
                defer { _i += 1 }
                return (key: Key(rawValue: _pares[_i].0), value: _pares[_i].1)
            }

            public typealias Element = (key: CMSampleBuffer.PerSampleAttachmentsDictionary.Key, value: Any)
        }

        public func makeIterator() -> CMSampleBuffer.PerSampleAttachmentsDictionary.Iterator {
            Iterator(_cmPairs(_dict))
        }

        /// o valor CF guardado (CFBoolean, CFNumber...); Bool, inteiros e Double viram o tipo CF do macOS ao gravar
        public subscript(key: CMSampleBuffer.PerSampleAttachmentsDictionary.Key) -> Any? {
            get {
                let k = Unmanaged.passUnretained(key.rawValue).toOpaque()
                guard let v = CFDictionaryGetValue(_dict, k) else { return nil }
                return Unmanaged<AnyObject>.fromOpaque(v).takeUnretainedValue()
            }
            nonmutating set {
                let k = Unmanaged.passUnretained(key.rawValue).toOpaque()
                guard let novo = newValue else {
                    CFDictionaryRemoveValue(_dict, k)
                    return
                }
                let o = _cmObjetoCF(novo)
                withExtendedLifetime(o) { CFDictionarySetValue(_dict, k, Unmanaged.passUnretained(o).toOpaque()) }
            }
        }
    }

    public struct SampleAttachmentsArray: Collection, @unchecked Sendable {
        internal let _arr: CFArray?
        public var startIndex: Int
        public var endIndex: Int

        internal init(_ arr: CFArray?) {
            _arr = arr
            startIndex = 0
            endIndex = arr.map(CFArrayGetCount) ?? 0
        }

        public func index(after i: Int) -> Int { i + 1 }

        public typealias Index = Int

        public subscript(sample: Int) -> CMSampleBuffer.PerSampleAttachmentsDictionary {
            get {
                precondition(sample >= startIndex && sample < endIndex, "SampleAttachmentsArray: índice fora")
                let p = CFArrayGetValueAtIndex(_arr!, sample)!
                return PerSampleAttachmentsDictionary(_dict: Unmanaged<CFMutableDictionary>.fromOpaque(p)
                    .takeUnretainedValue())
            }
            _modify {
                // o dicionário é o do próprio sample buffer: o que o chamador gravar já fica nele
                var d = self[sample]
                yield &d
            }
        }

        public typealias Element = CMSampleBuffer.PerSampleAttachmentsDictionary
        public typealias Indices = DefaultIndices<CMSampleBuffer.SampleAttachmentsArray>
        public typealias Iterator = IndexingIterator<CMSampleBuffer.SampleAttachmentsArray>
        public typealias SubSequence = Swift.Slice<CMSampleBuffer.SampleAttachmentsArray>
    }

    /// o CFArray de anexos por amostra (criado se ainda não existe, como createIfNecessary = true)
    public var sampleAttachments: CMSampleBuffer.SampleAttachmentsArray {
        get { SampleAttachmentsArray(CMSampleBufferGetSampleAttachmentsArray(self, true)) }
        _modify {
            var a = SampleAttachmentsArray(CMSampleBufferGetSampleAttachmentsArray(self, true))
            yield &a
        }
    }
}

/// o objeto CF de um valor Swift, como a ponte do Foundation faria (Bool → CFBoolean, número → CFNumber)
internal func _cmObjetoCF(_ v: Any) -> AnyObject {
    switch v {
    case let b as Bool: return _cmBool(b)
    case let i as Int: return _cmNumberInt64(Int64(i))
    case let i as Int32: return _cmNumberInt64(Int64(i))
    case let i as Int64: return _cmNumberInt64(i)
    case let i as UInt32: return _cmNumberInt64(Int64(i))
    case let d as Double: return _cmNumberDouble(d)
    case let f as Float: return _cmNumberDouble(Double(f))
    case let s as String: return _cmCFString(s)
    case let o as _CMObjetoCF: return o.objeto
    case let d as [String: any Sendable]: return _cmDictionary(d.map { (_cmCFString($0.key), _cmObjetoCF($0.value)) })
    case let a as [any Sendable]: return _cmArray(a.map(_cmObjetoCF))
    default: return v as AnyObject
    }
}

// ---------------------------------------------------------------- SingleSampleBuffers

extension CMSampleBuffer {
    public struct SingleSampleBuffers: Sequence, @unchecked Sendable {
        public typealias Element = CMSampleBuffer
        internal let _amostras: [CMSampleBuffer]

        public struct Iterator: IteratorProtocol, @unchecked Sendable {
            internal let _amostras: [CMSampleBuffer]
            internal var _i = 0
            internal init(_ a: [CMSampleBuffer]) { _amostras = a }

            public mutating func next() -> CMSampleBuffer? {
                guard _i < _amostras.count else { return nil }
                defer { _i += 1 }
                return _amostras[_i]
            }

            public typealias Element = CMSampleBuffer
        }

        public func makeIterator() -> CMSampleBuffer.SingleSampleBuffers.Iterator { Iterator(_amostras) }
    }

    /// um CMSampleBuffer por amostra (CMSampleBufferCallBlockForEachSample)
    public func singleSampleBuffers() throws -> CMSampleBuffer.SingleSampleBuffers {
        var r: [CMSampleBuffer] = []
        try _cmCheck(CMSampleBufferCallBlockForEachSample(self) { sb, _ in
            r.append(sb)
            return 0
        })
        return SingleSampleBuffers(_amostras: r)
    }
}

// ---------------------------------------------------------------- chaves

extension CMSampleBuffer {
    public struct AttachmentKey: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
        public typealias RawValue = CFString
        public typealias _ObjectiveCType = CFString
        public var rawValue: CFString
        public init(rawValue: CFString) { self.rawValue = rawValue }
        public static let resetDecoderBeforeDecoding =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_ResetDecoderBeforeDecoding)
        public static let drainAfterDecoding = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_DrainAfterDecoding)
        public static let postNotificationWhenConsumed =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_PostNotificationWhenConsumed)
        public static let resumeOutput = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_ResumeOutput)
        public static let transitionID = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_TransitionID)
        public static let trimDurationAtStart = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_TrimDurationAtStart)
        public static let trimDurationAtEnd = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_TrimDurationAtEnd)
        public static let speedMultiplier = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_SpeedMultiplier)
        public static let reverse = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_Reverse)
        public static let fillDiscontinuitiesWithSilence =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_FillDiscontinuitiesWithSilence)
        public static let emptyMedia = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_EmptyMedia)
        public static let permanentEmptyMedia = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_PermanentEmptyMedia)
        public static let displayEmptyMediaImmediately =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_DisplayEmptyMediaImmediately)
        public static let endsPreviousSampleDuration =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_EndsPreviousSampleDuration)
        public static let sampleReferenceURL = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_SampleReferenceURL)
        public static let sampleReferenceByteOffset =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_SampleReferenceByteOffset)
        public static let gradualDecoderRefresh =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_GradualDecoderRefresh)
        public static let droppedFrameReason = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_DroppedFrameReason)
        public static let droppedFrameReasonInfo =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_DroppedFrameReasonInfo)
        public static let stillImageLensStabilizationInfo =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_StillImageLensStabilizationInfo)
        public static let cameraIntrinsicMatrix =
            AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_CameraIntrinsicMatrix)
        public static let forceKeyFrame = AttachmentKey(rawValue: kCMSampleBufferAttachmentKey_ForceKeyFrame)
    }

    public struct NotificationKey: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
        public typealias RawValue = CFString
        public typealias _ObjectiveCType = CFString
        public var rawValue: CFString
        public init(rawValue: CFString) { self.rawValue = rawValue }
        public static let status = NotificationKey(rawValue: kCMSampleBufferNotificationParameter_OSStatus)
    }
}
