// mOS — overlay Swift do CMFormatDescription (onda 5 da cobertura do SDK): os tipos Swift que o SDK da Apple põe em
// CMFormatDescription (Extensions, Extensions.Key, Extensions.Value e os valores tipados, MediaType, MediaSubType,
// EqualityMask, TimeCode, os inits da trampolina), com as assinaturas do .swiftinterface para os nomes mangled
// ($sSo22CMFormatDescriptionRefa9CoreMediaE...) saírem iguais. Por baixo, a API C do libSystem (cm_descricoes.c,
// cm_amostra.c, openbot_cm.c) declarada em include/CoreMedia_onda5.h. Os textos das chaves e os FourCC são os do
// CoreMedia do macOS. Sem o Foundation Swift (o binário do framework não liga no libswiftFoundation): o
// _ObjectiveCType dos FourCC é o CFNumber (o NSNumber do libSystem é o mesmo objeto) e os erros saem com o domínio
// NSOSStatusErrorDomain e o OSStatus da função C, que é o NSError que o macOS lança.
// Este arquivo é gerado de tools-rascunho (lista de constantes) mais o esqueleto escrito à mão; edite-o direto.
import CoreFoundation
import CoreGraphics

// ---------------------------------------------------------------- utilitários CF sem o Foundation

internal let _cmUTF8 = CFStringEncoding(0x0800_0100) // kCFStringEncodingUTF8

@usableFromInline
internal func _cmCFString(_ s: String) -> CFString {
    var s = s
    return s.withUTF8 { b in
        CFStringCreateWithBytes(nil, b.baseAddress, b.count, _cmUTF8, false)!
    }
}

internal func _cmString(_ s: CFString) -> String {
    let n = CFStringGetLength(s)
    if n == 0 { return "" }
    var u = [UInt16](repeating: 0, count: n)
    u.withUnsafeMutableBufferPointer { CFStringGetCharacters(s, CFRange(location: 0, length: n), $0.baseAddress!) }
    return String(decoding: u, as: UTF16.self)
}

internal func _cmIsType(_ o: AnyObject, _ id: CFTypeID) -> Bool { CFGetTypeID(o) == id }

internal func _cmAsString(_ o: AnyObject?) -> CFString? {
    guard let o = o, _cmIsType(o, CFStringGetTypeID()) else { return nil }
    return unsafeBitCast(o, to: CFString.self)
}

internal func _cmAsDictionary(_ o: AnyObject?) -> CFDictionary? {
    guard let o = o, _cmIsType(o, CFDictionaryGetTypeID()) else { return nil }
    return unsafeBitCast(o, to: CFDictionary.self)
}

internal func _cmAsArray(_ o: AnyObject?) -> CFArray? {
    guard let o = o, _cmIsType(o, CFArrayGetTypeID()) else { return nil }
    return unsafeBitCast(o, to: CFArray.self)
}

internal func _cmAsData(_ o: AnyObject?) -> CFData? {
    guard let o = o, _cmIsType(o, CFDataGetTypeID()) else { return nil }
    return unsafeBitCast(o, to: CFData.self)
}

internal func _cmNumberInt64(_ v: Int64) -> CFNumber {
    var v = v
    return CFNumberCreate(nil, CFNumberType.sInt64Type, &v)!
}

internal func _cmNumberDouble(_ v: Double) -> CFNumber {
    var v = v
    return CFNumberCreate(nil, CFNumberType.float64Type, &v)!
}

/// o número CF de um Numeric qualquer: inteiro vira SInt64, ponto flutuante vira Float64
internal func _cmNumber<T: Numeric>(_ value: T) -> CFNumber {
    if let i = value as? any BinaryInteger { return _cmNumberInt64(Int64(truncatingIfNeeded: i)) }
    if let f = value as? any BinaryFloatingPoint { return _cmNumberDouble(Double(f)) }
    if let c = value as? CGFloat { return _cmNumberDouble(Double(c)) }
    return _cmNumberInt64(0)
}

internal func _cmInt64(_ o: AnyObject?) -> Int64? {
    guard let o = o else { return nil }
    if _cmIsType(o, CFBooleanGetTypeID()) {
        return CFBooleanGetValue(unsafeBitCast(o, to: CFBoolean.self)) ? 1 : 0
    }
    guard _cmIsType(o, CFNumberGetTypeID()) else { return nil }
    var v: Int64 = 0
    _ = CFNumberGetValue(unsafeBitCast(o, to: CFNumber.self), CFNumberType.sInt64Type, &v)
    return v
}

internal func _cmDouble(_ o: AnyObject?) -> Double? {
    guard let o = o, _cmIsType(o, CFNumberGetTypeID()) else { return nil }
    var v: Double = 0
    _ = CFNumberGetValue(unsafeBitCast(o, to: CFNumber.self), CFNumberType.float64Type, &v)
    return v
}

internal func _cmDictionary(_ pares: [(CFString, AnyObject)]) -> CFDictionary {
    var k = pares.map { UnsafeRawPointer(Unmanaged.passUnretained($0.0).toOpaque()) as UnsafeRawPointer? }
    var v = pares.map { UnsafeRawPointer(Unmanaged.passUnretained($0.1).toOpaque()) as UnsafeRawPointer? }
    return withExtendedLifetime(pares) {
        k.withUnsafeMutableBufferPointer { kb in
            v.withUnsafeMutableBufferPointer { vb in
                withUnsafePointer(to: kCFTypeDictionaryKeyCallBacks) { kc in
                    withUnsafePointer(to: kCFTypeDictionaryValueCallBacks) { vc in
                        CFDictionaryCreate(nil, kb.baseAddress, vb.baseAddress, pares.count, kc, vc)!
                    }
                }
            }
        }
    }
}

internal func _cmDictionary(_ d: [CFString: CFPropertyList]) -> CFDictionary {
    _cmDictionary(d.map { ($0.key, $0.value) })
}

internal func _cmPairs(_ d: CFDictionary) -> [(CFString, AnyObject)] {
    let n = CFDictionaryGetCount(d)
    if n <= 0 { return [] }
    var k = [UnsafeRawPointer?](repeating: nil, count: n)
    var v = [UnsafeRawPointer?](repeating: nil, count: n)
    k.withUnsafeMutableBufferPointer { kb in
        v.withUnsafeMutableBufferPointer { vb in CFDictionaryGetKeysAndValues(d, kb.baseAddress, vb.baseAddress) }
    }
    var out: [(CFString, AnyObject)] = []
    for i in 0..<n {
        guard let kp = k[i], let vp = v[i] else { continue }
        let ko = Unmanaged<AnyObject>.fromOpaque(kp).takeUnretainedValue()
        let vo = Unmanaged<AnyObject>.fromOpaque(vp).takeUnretainedValue()
        if let ks = _cmAsString(ko) { out.append((ks, vo)) }
    }
    return out
}

internal func _cmArray(_ a: [AnyObject]) -> CFArray {
    var p = a.map { UnsafeRawPointer(Unmanaged.passUnretained($0).toOpaque()) as UnsafeRawPointer? }
    return withExtendedLifetime(a) {
        p.withUnsafeMutableBufferPointer { b in
            withUnsafePointer(to: kCFTypeArrayCallBacks) { cb in CFArrayCreate(nil, b.baseAddress, a.count, cb)! }
        }
    }
}

internal func _cmElements(_ a: CFArray) -> [AnyObject] {
    let n = CFArrayGetCount(a)
    var out: [AnyObject] = []
    out.reserveCapacity(max(n, 0))
    for i in 0..<max(n, 0) {
        if let p = CFArrayGetValueAtIndex(a, i) { out.append(Unmanaged<AnyObject>.fromOpaque(p).takeUnretainedValue()) }
    }
    return out
}

internal func _cmBool(_ b: Bool) -> CFBoolean { b ? kCFBooleanTrue : kCFBooleanFalse }

/// o erro que os inits e os métodos que lançam devolvem: ao virar NSError (a ponte do runtime usa _domain e _code)
/// sai NSOSStatusErrorDomain com o OSStatus da função C, como no macOS
internal struct _CMOSStatusError: Error {
    let status: Int32
    var _domain: String { "NSOSStatusErrorDomain" }
    var _code: Int { Int(status) }
}

// os códigos de CMFormatDescription.h
internal let _cmFormatDescriptionErrorInvalidParameter: Int32 = -12710
internal let _cmFormatDescriptionErrorValueNotAvailable: Int32 = -12718

internal func _cmCheck(_ status: Int32) throws {
    if status != 0 { throw _CMOSStatusError(status: status) }
}

// ---------------------------------------------------------------- protocolos de apoio do overlay

public protocol _CMInitTrampoline<T> {
    associatedtype T: AnyObject
    init(referencing: Self.T)
}

// a testemunha de init(referencing:) dos tipos CF que são o próprio T (CMFormatDescription, CMClock...)
extension _CMInitTrampoline where Self.T == Self {
    public init(referencing value: Self.T) { self = value }
}

public protocol _CMObjectiveCBridgeableWithRawValue: Hashable, RawRepresentable, _ObjectiveCBridgeable {}

extension _CMObjectiveCBridgeableWithRawValue where Self.RawValue: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(rawValue) }
}

extension _CMObjectiveCBridgeableWithRawValue where Self.RawValue == CFString, Self._ObjectiveCType == CFString {
    public func _bridgeToObjectiveC() -> Self._ObjectiveCType { rawValue }
    public static func _forceBridgeFromObjectiveC(_ source: Self._ObjectiveCType, result: inout Self?) {
        result = Self(rawValue: source)
    }
    public static func _conditionallyBridgeFromObjectiveC(_ source: Self._ObjectiveCType, result: inout Self?) -> Bool {
        result = Self(rawValue: source)
        return result != nil
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: Self._ObjectiveCType?) -> Self {
        Self(rawValue: source ?? _cmCFString(""))!
    }
}

extension _CMObjectiveCBridgeableWithRawValue
where Self.RawValue: _ObjectiveCBridgeable, Self._ObjectiveCType == Self.RawValue._ObjectiveCType {
    public func _bridgeToObjectiveC() -> Self._ObjectiveCType { rawValue._bridgeToObjectiveC() }
    public static func _forceBridgeFromObjectiveC(_ source: Self._ObjectiveCType, result: inout Self?) {
        result = Self(rawValue: RawValue._unconditionallyBridgeFromObjectiveC(source))
    }
    public static func _conditionallyBridgeFromObjectiveC(_ source: Self._ObjectiveCType, result: inout Self?) -> Bool {
        var r: RawValue?
        guard RawValue._conditionallyBridgeFromObjectiveC(source, result: &r), let r = r else { return false }
        result = Self(rawValue: r)
        return result != nil
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: Self._ObjectiveCType?) -> Self {
        Self(rawValue: RawValue._unconditionallyBridgeFromObjectiveC(source))!
    }
}

/// a ponte dos tipos com rawValue inteiro (FourCC, flags, justificação): o objeto ObjC é o CFNumber
public protocol _CMFormatDescriptionFourCCConvertible: _CMObjectiveCBridgeableWithRawValue, CustomStringConvertible
where Self.RawValue == UInt32, Self._ObjectiveCType == CFNumber {}

extension _CMFormatDescriptionFourCCConvertible {
    /// o FourCC entre aspas simples, como no macOS ('vide'); byte fora do ASCII visível sai como número
    public var description: String {
        let b = [UInt8(truncatingIfNeeded: rawValue >> 24), UInt8(truncatingIfNeeded: rawValue >> 16),
                 UInt8(truncatingIfNeeded: rawValue >> 8), UInt8(truncatingIfNeeded: rawValue)]
        if b.allSatisfy({ $0 >= 0x20 && $0 < 0x7f }) {
            return "'" + String(decoding: b, as: UTF8.self) + "'"
        }
        return String(rawValue)
    }

    /// os quatro primeiros bytes UTF-8 da cadeia, completados com espaço
    public init(string: String) {
        var v: UInt32 = 0
        var n = 0
        for c in string.utf8.prefix(4) { v = (v << 8) | UInt32(c); n += 1 }
        while n < 4 { v = (v << 8) | 0x20; n += 1 }
        self.init(rawValue: v)!
    }
}

/// a ponte de um rawValue numérico qualquer (UInt32, UInt8, Int8) para CFNumber e de volta
internal protocol _CMNumericBridge: _CMObjectiveCBridgeableWithRawValue where RawValue: BinaryInteger {}

extension _CMNumericBridge {
    public func _bridgeToObjectiveC() -> CFNumber { _cmNumberInt64(Int64(rawValue)) }
    public static func _forceBridgeFromObjectiveC(_ source: CFNumber, result: inout Self?) {
        result = Self(rawValue: RawValue(truncatingIfNeeded: _cmInt64(source) ?? 0))
    }
    public static func _conditionallyBridgeFromObjectiveC(_ source: CFNumber, result: inout Self?) -> Bool {
        guard let v = _cmInt64(source) else { return false }
        result = Self(rawValue: RawValue(truncatingIfNeeded: v))
        return result != nil
    }
    public static func _unconditionallyBridgeFromObjectiveC(_ source: CFNumber?) -> Self {
        Self(rawValue: RawValue(truncatingIfNeeded: source.flatMap { _cmInt64($0) } ?? 0))!
    }
}

// ---------------------------------------------------------------- Extensions, Key e Value

extension CMFormatDescription {
    public struct Extensions: @unchecked Sendable {
        internal var _base: [CFString: CFPropertyList]

        public struct Key: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
            public typealias RawValue = CFString
            public typealias _ObjectiveCType = CFString
            public var rawValue: CFString
            public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let originalCompressionSettings = Key(rawValue: _cmCFString("com.apple.fig.format_description.original_compression_settings"))
    public static let sampleDescriptionExtensionAtoms = Key(rawValue: _cmCFString("SampleDescriptionExtensionAtoms"))
    public static let verbatimSampleDescription = Key(rawValue: _cmCFString("VerbatimSampleDescription"))
    public static let verbatimISOSampleEntry = Key(rawValue: _cmCFString("VerbatimISOSampleEntry"))
    public static let formatName = Key(rawValue: _cmCFString("FormatName"))
    public static let depth = Key(rawValue: _cmCFString("Depth"))
    public static let cleanAperture = Key(rawValue: _cmCFString("CVCleanAperture"))
    public static let fieldCount = Key(rawValue: _cmCFString("CVFieldCount"))
    public static let fieldDetail = Key(rawValue: _cmCFString("CVFieldDetail"))
    public static let pixelAspectRatio = Key(rawValue: _cmCFString("CVPixelAspectRatio"))
    public static let colorPrimaries = Key(rawValue: _cmCFString("CVImageBufferColorPrimaries"))
    public static let transferFunction = Key(rawValue: _cmCFString("CVImageBufferTransferFunction"))
    public static let gammaLevel = Key(rawValue: _cmCFString("CVImageBufferGammaLevel"))
    public static let yCbCrMatrix = Key(rawValue: _cmCFString("CVImageBufferYCbCrMatrix"))
    public static let fullRangeVideo = Key(rawValue: _cmCFString("FullRangeVideo"))
    public static let iccProfile = Key(rawValue: _cmCFString("CVImageBufferICCProfile"))
    public static let bytesPerRow = Key(rawValue: _cmCFString("CVBytesPerRow"))
    public static let chromaLocationTopField = Key(rawValue: _cmCFString("CVImageBufferChromaLocationTopField"))
    public static let chromaLocationBottomField = Key(rawValue: _cmCFString("CVImageBufferChromaLocationBottomField"))
    public static let conformsToMPEG2VideoProfile = Key(rawValue: _cmCFString("ConformsToMPEG2VideoProfile"))
    public static var protectedContentOriginalFormat: Key { Key(rawValue: _cmCFString("CommonEncryptionOriginalFormat")) }
    public static let temporalQuality = Key(rawValue: _cmCFString("TemporalQuality"))
    public static let spatialQuality = Key(rawValue: _cmCFString("SpatialQuality"))
    public static let version = Key(rawValue: _cmCFString("Version"))
    public static let revisionLevel = Key(rawValue: _cmCFString("RevisionLevel"))
    public static let vendor = Key(rawValue: _cmCFString("Vendor"))
    public static let masteringDisplayColorVolume = Key(rawValue: _cmCFString("MasteringDisplayColorVolume"))
    public static let contentLightLevelInfo = Key(rawValue: _cmCFString("ContentLightLevelInfo"))
    public static var contentColorVolume: Key { Key(rawValue: _cmCFString("ContentColorVolume")) }
    public static let alternativeTransferCharacteristics = Key(rawValue: _cmCFString("AlternativeTransferCharacteristics"))
    public static let auxiliaryTypeInfo = Key(rawValue: _cmCFString("AuxiliaryTypeInfo"))
    public static let alphaChannelMode = Key(rawValue: _cmCFString("AlphaChannelMode"))
    public static let containsAlphaChannel = Key(rawValue: _cmCFString("ContainsAlphaChannel"))
    public static let displayFlags = Key(rawValue: _cmCFString("DisplayFlags"))
    public static let backgroundColor = Key(rawValue: _cmCFString("BackgroundColor"))
    public static let defaultTextBox = Key(rawValue: _cmCFString("DefaultTextBox"))
    public static let defaultStyle = Key(rawValue: _cmCFString("DefaultStyle"))
    public static let horizontalJustification = Key(rawValue: _cmCFString("HorizontalJustification"))
    public static let verticalJustification = Key(rawValue: _cmCFString("VerticalJustification"))
    public static let fontTable = Key(rawValue: _cmCFString("FontTable"))
    public static let textJustification = Key(rawValue: _cmCFString("TextJustification"))
    public static let defaultFontName = Key(rawValue: _cmCFString("DefaultFontName"))
    public static let sourceReferenceName = Key(rawValue: _cmCFString("TimeCode_SourceReferenceName"))
    public static let metadataKeyTable = Key(rawValue: _cmCFString("MetadataKeyTable"))
    public static let ambientViewingEnvironment = Key(rawValue: _cmCFString("AmbientViewingEnvironment"))
    public static let bitsPerComponent = Key(rawValue: _cmCFString("BitsPerComponent"))
    public static var horizontalFieldOfView: Key { Key(rawValue: _cmCFString("HorizontalFieldOfView")) }
    public static var logTransferFunction: Key { Key(rawValue: _cmCFString("LogTransferFunction")) }
    public static var heroEye: Key { Key(rawValue: _cmCFString("HeroEye")) }
    public static var stereoCameraBaseline: Key { Key(rawValue: _cmCFString("StereoCameraBaseline")) }
    public static var horizontalDisparityAdjustment: Key { Key(rawValue: _cmCFString("HorizontalDisparityAdjustment")) }
    public static var hasLeftStereoEyeView: Key { Key(rawValue: _cmCFString("HasLeftStereoEyeView")) }
    public static var hasRightStereoEyeView: Key { Key(rawValue: _cmCFString("HasRightStereoEyeView")) }
    public static var hasAdditionalViews: Key { Key(rawValue: _cmCFString("HasAdditionalViews")) }
    public static let convertedFromExternalSphericalTags = Key(rawValue: _cmCFString("ConvertedFromExternalSphericalTags"))
    public static var projectionKind: Key { Key(rawValue: _cmCFString("ProjectionKind")) }
    public static let viewPackingKind = Key(rawValue: _cmCFString("ViewPackingKind"))
    public static let cameraCalibrationDataLensCollection = Key(rawValue: _cmCFString("CameraCalibrationDataLensCollection"))
        }

        public struct Value: @unchecked Sendable {
            public var propertyListRepresentation: CFPropertyList
            public init(_ plist: CFPropertyList) { propertyListRepresentation = plist }

            public static func number<T>(_ value: T) -> CMFormatDescription.Extensions.Value where T: Numeric {
                Value(_cmNumber(value))
            }
            public static func string(_ value: String) -> CMFormatDescription.Extensions.Value {
                Value(_cmCFString(value))
            }
            public static func string(_ value: CFString) -> CMFormatDescription.Extensions.Value { Value(value) }
            public static func data(_ value: CFData) -> CMFormatDescription.Extensions.Value { Value(value) }

            /// o dicionário kCMFormatDescriptionExtension_CleanAperture (Width, Height, HorizontalOffset, VerticalOffset)
            public static func cleanAperture<Width, Height, Horizontal, Vertical>(
                width: Width, height: Height, horizontalOffet: Horizontal, verticalOffset: Vertical
            ) -> CMFormatDescription.Extensions.Value
            where Width: Numeric, Height: Numeric, Horizontal: Numeric, Vertical: Numeric {
                Value(_cmDictionary([(_cmCFString("Width"), _cmNumber(width)), (_cmCFString("Height"), _cmNumber(height)),
                                     (_cmCFString("HorizontalOffset"), _cmNumber(horizontalOffet)),
                                     (_cmCFString("VerticalOffset"), _cmNumber(verticalOffset))]))
            }

            /// a forma racional: cada campo em ...AsRational ([numerador, denominador]) e o quociente no campo simples
            public static func cleanAperture(
                width: (numerator: Int, denominator: Int), height: (numerator: Int, denominator: Int),
                horizontalOffet: (numerator: Int, denominator: Int), verticalOffset: (numerator: Int, denominator: Int)
            ) -> CMFormatDescription.Extensions.Value {
                var p: [(CFString, AnyObject)] = []
                for (nome, r) in [("Width", width), ("Height", height), ("HorizontalOffset", horizontalOffet),
                                  ("VerticalOffset", verticalOffset)] {
                    let q = r.denominator == 0 ? 0 : Double(r.numerator) / Double(r.denominator)
                    p.append((_cmCFString(nome), _cmNumberDouble(q)))
                    p.append((_cmCFString(nome + "AsRational"),
                              _cmArray([_cmNumberInt64(Int64(r.numerator)), _cmNumberInt64(Int64(r.denominator))])))
                }
                return Value(_cmDictionary(p))
            }

            public struct FieldDetail: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let temporalTopFirst = FieldDetail(rawValue: _cmCFString("TemporalTopFirst"))
    public static let temporalBottomFirst = FieldDetail(rawValue: _cmCFString("TemporalBottomFirst"))
    public static let spatialFirstLineEarly = FieldDetail(rawValue: _cmCFString("SpatialFirstLineEarly"))
    public static let spatialFirstLineLate = FieldDetail(rawValue: _cmCFString("SpatialFirstLineLate"))
            }
            public static func fieldDetail(_ fieldDetail: FieldDetail) -> CMFormatDescription.Extensions.Value {
                Value(fieldDetail.rawValue)
            }

            public static func pixelAspectRatio<Horizontal, Vertical>(
                horizontalSpacing: Horizontal, verticalSpacing: Vertical
            ) -> CMFormatDescription.Extensions.Value where Horizontal: Numeric, Vertical: Numeric {
                Value(_cmDictionary([(_cmCFString("HorizontalSpacing"), _cmNumber(horizontalSpacing)),
                                     (_cmCFString("VerticalSpacing"), _cmNumber(verticalSpacing))]))
            }

            public struct ColorPrimaries: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let itu_R_709_2 = ColorPrimaries(rawValue: _cmCFString("ITU_R_709_2"))
    public static let ebu_3213 = ColorPrimaries(rawValue: _cmCFString("EBU_3213"))
    public static let smpte_C = ColorPrimaries(rawValue: _cmCFString("SMPTE_C"))
    public static let dci_P3 = ColorPrimaries(rawValue: _cmCFString("DCI_P3"))
    public static let p3_D65 = ColorPrimaries(rawValue: _cmCFString("P3_D65"))
    public static let itu_R_2020 = ColorPrimaries(rawValue: _cmCFString("ITU_R_2020"))
    public static let p22 = ColorPrimaries(rawValue: _cmCFString("P22"))
            }
            public static func colorPrimaries(_ colorPrimaries: ColorPrimaries) -> CMFormatDescription.Extensions.Value {
                Value(colorPrimaries.rawValue)
            }

            public struct TransferFunction: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let itu_R_709_2 = TransferFunction(rawValue: _cmCFString("ITU_R_709_2"))
    public static let smpte_240M_1995 = TransferFunction(rawValue: _cmCFString("SMPTE_240M_1995"))
    public static let useGamma = TransferFunction(rawValue: _cmCFString("UseGamma"))
    public static let itu_R_2020 = TransferFunction(rawValue: _cmCFString("ITU_R_2020"))
    public static let smpte_ST_428_1 = TransferFunction(rawValue: _cmCFString("SMPTE_ST_428_1"))
    public static let smpte_ST_2084_PQ = TransferFunction(rawValue: _cmCFString("SMPTE_ST_2084_PQ"))
    public static let itu_R_2100_HLG = TransferFunction(rawValue: _cmCFString("ITU_R_2100_HLG"))
    public static let linear = TransferFunction(rawValue: _cmCFString("Linear"))
    public static let sRGB = TransferFunction(rawValue: _cmCFString("IEC_sRGB"))
            }
            public static func transferFunction(_ transferFunction: TransferFunction)
                -> CMFormatDescription.Extensions.Value { Value(transferFunction.rawValue) }

            public struct YCbCrMatrix: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let itu_R_709_2 = YCbCrMatrix(rawValue: _cmCFString("ITU_R_709_2"))
    public static let itu_R_601_4 = YCbCrMatrix(rawValue: _cmCFString("ITU_R_601_4"))
    public static let smpted_240M_1995 = YCbCrMatrix(rawValue: _cmCFString("SMPTE_240M_1995"))
    public static let itu_R_2020 = YCbCrMatrix(rawValue: _cmCFString("ITU_R_2020"))
            }
            public static func yCbCrMatrix(_ yCbCrMatrix: YCbCrMatrix) -> CMFormatDescription.Extensions.Value {
                Value(yCbCrMatrix.rawValue)
            }

            public struct ChromaLocation: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let left = ChromaLocation(rawValue: _cmCFString("Left"))
    public static let center = ChromaLocation(rawValue: _cmCFString("Center"))
    public static let topLeft = ChromaLocation(rawValue: _cmCFString("TopLeft"))
    public static let top = ChromaLocation(rawValue: _cmCFString("Top"))
    public static let bottomLeft = ChromaLocation(rawValue: _cmCFString("BottomLeft"))
    public static let bottom = ChromaLocation(rawValue: _cmCFString("Bottom"))
    public static let dv420 = ChromaLocation(rawValue: _cmCFString("DV 4:2:0"))
            }
            public static func chromaLocation(_ chromaLocation: ChromaLocation) -> CMFormatDescription.Extensions.Value {
                Value(chromaLocation.rawValue)
            }

            public struct MPEG2VideoProfile: _CMFormatDescriptionFourCCConvertible, _CMNumericBridge, @unchecked Sendable {
                public typealias RawValue = UInt32
                public typealias _ObjectiveCType = CFNumber
                public var rawValue: FourCharCode
                public init(rawValue: FourCharCode) { self.rawValue = rawValue }
                public init(rawValue: Int32) { self.rawValue = UInt32(bitPattern: rawValue) }
    public static let hdv_720p30 = MPEG2VideoProfile(rawValue: FourCharCode(1751414321))
    public static let hdv_1080i60 = MPEG2VideoProfile(rawValue: FourCharCode(1751414322))
    public static let hdv_1080i50 = MPEG2VideoProfile(rawValue: FourCharCode(1751414323))
    public static let hdv_720p24 = MPEG2VideoProfile(rawValue: FourCharCode(1751414324))
    public static let hdv_720p25 = MPEG2VideoProfile(rawValue: FourCharCode(1751414325))
    public static let hdv_1080p24 = MPEG2VideoProfile(rawValue: FourCharCode(1751414326))
    public static let hdv_1080p25 = MPEG2VideoProfile(rawValue: FourCharCode(1751414327))
    public static let hdv_1080p30 = MPEG2VideoProfile(rawValue: FourCharCode(1751414328))
    public static let hdv_720p60 = MPEG2VideoProfile(rawValue: FourCharCode(1751414329))
    public static let hdv_720p50 = MPEG2VideoProfile(rawValue: FourCharCode(1751414369))
    public static let xdcam_HD_1080i60_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849778))
    public static let xdcam_HD_1080i50_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849779))
    public static let xdcam_HD_1080p24_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849782))
    public static let xdcam_HD_1080p25_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849783))
    public static let xdcam_HD_1080p30_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849784))
    public static let xdcam_EX_720p24_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849780))
    public static let xdcam_EX_720p25_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849781))
    public static let xdcam_EX_720p30_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849777))
    public static let xdcam_EX_720p50_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849825))
    public static let xdcam_EX_720p60_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849785))
    public static let xdcam_EX_1080i60_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849826))
    public static let xdcam_EX_1080i50_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849827))
    public static let xdcam_EX_1080p24_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849828))
    public static let xdcam_EX_1080p25_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849829))
    public static let xdcam_EX_1080p30_VBR35 = MPEG2VideoProfile(rawValue: FourCharCode(2019849830))
    public static let xdcam_HD422_720p50_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833185))
    public static let xdcam_HD422_720p60_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833145))
    public static let xdcam_HD422_1080i60_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833186))
    public static let xdcam_HD422_1080i50_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833187))
    public static let xdcam_HD422_1080p24_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833188))
    public static let xdcam_HD422_1080p25_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833189))
    public static let xdcam_HD422_1080p30_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833190))
    public static let xdcam_HD_540p = MPEG2VideoProfile(rawValue: FourCharCode(2019846244))
    public static let xdcam_HD422_540p = MPEG2VideoProfile(rawValue: FourCharCode(2019846194))
    public static let xdcam_HD422_720p24_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833140))
    public static let xdcam_HD422_720p25_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833141))
    public static let xdcam_HD422_720p30_CBR50 = MPEG2VideoProfile(rawValue: FourCharCode(2019833137))
    public static let xf = MPEG2VideoProfile(rawValue: FourCharCode(2019981873))
            }
            /// kCMFormatDescriptionExtension_ConformsToMPEG2VideoProfile é um CFNumber (SInt32 com o FourCC)
            public static func mpeg2VideoProfile(_ mpeg2VideoProfile: MPEG2VideoProfile)
                -> CMFormatDescription.Extensions.Value {
                Value(_cmNumberInt64(Int64(Int32(bitPattern: mpeg2VideoProfile.rawValue))))
            }

            public struct Vendor: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let apple = Vendor(rawValue: _cmCFString("appl"))
            }
            public static func vendor(_ vendor: Vendor) -> CMFormatDescription.Extensions.Value { Value(vendor.rawValue) }
            public static func vendor(_ fourCC: String) -> CMFormatDescription.Extensions.Value {
                Value(_cmCFString(fourCC))
            }

            public struct AlphaChannelMode: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let straightAlpha = AlphaChannelMode(rawValue: _cmCFString("StraightAlpha"))
    public static let premultipliedAlpha = AlphaChannelMode(rawValue: _cmCFString("PremultipliedAlpha"))
            }
            public static func alphaChannelMode(_ alphaChannelMode: AlphaChannelMode)
                -> CMFormatDescription.Extensions.Value { Value(alphaChannelMode.rawValue) }

            /// a cor do texto QuickTime: componentes de 16 bits (0...65535), sem alfa
            public static func qtTextColor(red: CGFloat, green: CGFloat, blue: CGFloat, alpha: CGFloat)
                -> CMFormatDescription.Extensions.Value {
                Value(_cmDictionary([(_cmCFString("Red"), _cmNumberDouble(Double(red) * 65535)),
                                     (_cmCFString("Green"), _cmNumberDouble(Double(green) * 65535)),
                                     (_cmCFString("Blue"), _cmNumberDouble(Double(blue) * 65535))]))
            }

            /// a cor do texto 3GPP: componentes de 8 bits (0...255), com alfa
            public static func mobile3GPPTextColor(red: CGFloat, green: CGFloat, blue: CGFloat, alpha: CGFloat)
                -> CMFormatDescription.Extensions.Value {
                Value(_cmDictionary([(_cmCFString("Red"), _cmNumberDouble(Double(red) * 255)),
                                     (_cmCFString("Green"), _cmNumberDouble(Double(green) * 255)),
                                     (_cmCFString("Blue"), _cmNumberDouble(Double(blue) * 255)),
                                     (_cmCFString("Alpha"), _cmNumberDouble(Double(alpha) * 255))]))
            }

            /// kCMTextFormatDescriptionExtension_FontTable: o ID local da fonte (como cadeia) para o nome
            public static func fontTable(_ fontTable: [Int: String]) -> CMFormatDescription.Extensions.Value {
                Value(_cmDictionary(fontTable.map { (_cmCFString(String($0.key)), _cmCFString($0.value) as AnyObject) }))
            }

            public struct FontFace: OptionSet, _CMObjectiveCBridgeableWithRawValue, _CMNumericBridge, Sendable {
                public typealias _ObjectiveCType = CFNumber
                public var rawValue: UInt8
                public init(rawValue: UInt8) { self.rawValue = rawValue }
    public static let bold = FontFace(rawValue: 1)
    public static let italic = FontFace(rawValue: 2)
    public static let underline = FontFace(rawValue: 4)
    public static let all = FontFace(rawValue: 7)
            }

            public static func qtTextDefaultStyle(startChar: Int, height: Int, ascent: Int, localFontID: Int,
                                                  fontFace: FontFace, fontSize: Int,
                                                  foregroundColor: CMFormatDescription.Extensions.Value,
                                                  defaultFontName: String?) -> CMFormatDescription.Extensions.Value {
                var p: [(CFString, AnyObject)] = [
                    (_cmCFString("StartChar"), _cmNumberInt64(Int64(startChar))),
                    (_cmCFString("Height"), _cmNumberInt64(Int64(height))),
                    (_cmCFString("Ascent"), _cmNumberInt64(Int64(ascent))),
                    (_cmCFString("Font"), _cmNumberInt64(Int64(localFontID))),
                    (_cmCFString("FontFace"), _cmNumberInt64(Int64(fontFace.rawValue))),
                    (_cmCFString("FontSize"), _cmNumberInt64(Int64(fontSize))),
                    (_cmCFString("ForegroundColor"), foregroundColor.propertyListRepresentation),
                ]
                if let n = defaultFontName { p.append((_cmCFString("DefaultFontName"), _cmCFString(n))) }
                return Value(_cmDictionary(p))
            }

            public static func mobile3GPPTextDefaultStyle(startChar: Int, endChar: Int, localFontID: Int,
                                                          fontFace: FontFace, fontSize: Int,
                                                          foregroundColor: CMFormatDescription.Extensions.Value)
                -> CMFormatDescription.Extensions.Value {
                Value(_cmDictionary([
                    (_cmCFString("StartChar"), _cmNumberInt64(Int64(startChar))),
                    (_cmCFString("EndChar"), _cmNumberInt64(Int64(endChar))),
                    (_cmCFString("Font"), _cmNumberInt64(Int64(localFontID))),
                    (_cmCFString("FontFace"), _cmNumberInt64(Int64(fontFace.rawValue))),
                    (_cmCFString("FontSize"), _cmNumberInt64(Int64(fontSize))),
                    (_cmCFString("ForegroundColor"), foregroundColor.propertyListRepresentation),
                ]))
            }

            public static func textRect(top: Int, left: Int, bottom: Int, right: Int) -> CMFormatDescription.Extensions.Value {
                Value(_cmDictionary([(_cmCFString("Top"), _cmNumberInt64(Int64(top))),
                                     (_cmCFString("Left"), _cmNumberInt64(Int64(left))),
                                     (_cmCFString("Bottom"), _cmNumberInt64(Int64(bottom))),
                                     (_cmCFString("Right"), _cmNumberInt64(Int64(right)))]))
            }

            public struct TextDisplayFlags: _CMObjectiveCBridgeableWithRawValue, _CMNumericBridge, Sendable {
                public typealias _ObjectiveCType = CFNumber
                public var rawValue: CMTextDisplayFlags
                public init(rawValue: CMTextDisplayFlags) { self.rawValue = rawValue }
    public static let scrollIn = TextDisplayFlags(rawValue: 32)
    public static let scrollOut = TextDisplayFlags(rawValue: 64)
    public static let scrollDirectionMask = TextDisplayFlags(rawValue: 384)
    public static let scrollDirection_bottomToTop = TextDisplayFlags(rawValue: 0)
    public static let scrollDirection_rightToLeft = TextDisplayFlags(rawValue: 128)
    public static let scrollDirection_topToBottom = TextDisplayFlags(rawValue: 256)
    public static let scrollDirection_leftToRight = TextDisplayFlags(rawValue: 384)
    public static let continuousKaraoke = TextDisplayFlags(rawValue: 2048)
    public static let writeTextVertically = TextDisplayFlags(rawValue: 131072)
    public static let fillTextRegion = TextDisplayFlags(rawValue: 262144)
    public static let obeySubtitleFormatting = TextDisplayFlags(rawValue: 536870912)
    public static let forcedSubtitlesPresent = TextDisplayFlags(rawValue: 1073741824)
    public static let allSubtitlesForced = TextDisplayFlags(rawValue: 2147483648)
                /// só os bits da direção de rolagem (scrollDirectionMask)
                public var scrollDirection: TextDisplayFlags {
                    TextDisplayFlags(rawValue: rawValue & 0x0000_0180)
                }
            }
            public static func textDisplayFlags(_ textDisplayFlags: Set<TextDisplayFlags>)
                -> CMFormatDescription.Extensions.Value {
                Value(_cmNumberInt64(Int64(textDisplayFlags.reduce(UInt32(0)) { $0 | $1.rawValue })))
            }

            public struct TextJustification: _CMObjectiveCBridgeableWithRawValue, _CMNumericBridge, Sendable {
                public typealias _ObjectiveCType = CFNumber
                public var rawValue: Int8
                public init(rawValue: Int8) { self.rawValue = rawValue }
    public static let left = TextJustification(rawValue: 0)
    public static let top = TextJustification(rawValue: 0)
    public static let centered = TextJustification(rawValue: 1)
    public static let bottom = TextJustification(rawValue: -1)
    public static let right = TextJustification(rawValue: -1)
            }
            public static func textJustification(_ textJustification: TextJustification)
                -> CMFormatDescription.Extensions.Value { Value(_cmNumberInt64(Int64(textJustification.rawValue))) }

            /// kCMTimeCodeFormatDescriptionExtension_SourceReferenceName (Value e LangCode)
            public static func sourceReferenceName(value: String, langCode: Int) -> CMFormatDescription.Extensions.Value {
                Value(_cmDictionary([(_cmCFString("TimeCode_SourceReferenceName_Value"), _cmCFString(value)),
                                     (_cmCFString("TimeCode_SourceReferenceName_LangCode"),
                                      _cmNumberInt64(Int64(langCode)))]))
            }

            @frozen public struct LogTransferFunction: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let appleLog = LogTransferFunction(rawValue: _cmCFString("com.apple.rec2020.apple-log"))
    public static let appleLog2 = LogTransferFunction(rawValue: _cmCFString("com.apple.apple-wide-gamut.apple-log"))
            }
            public static func logTransferFunction(_ logTransferFunction: LogTransferFunction)
                -> CMFormatDescription.Extensions.Value { Value(logTransferFunction.rawValue) }

            public struct HeroEye: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let left = HeroEye(rawValue: _cmCFString("Left"))
    public static let right = HeroEye(rawValue: _cmCFString("Right"))
            }
            public static func heroEye(_ heroEye: HeroEye) -> CMFormatDescription.Extensions.Value { Value(heroEye.rawValue) }

            /// kCMFormatDescriptionExtension_ContentColorVolume: CFData com um byte de presença (primárias 0x20,
            /// mínima 0x10, máxima 0x08, média 0x04) e, para cada campo presente, inteiros de 32 bits little-endian:
            /// x (verde, azul, vermelho), y (verde, azul, vermelho), luminância mínima, máxima e média
            public struct ContentColorVolume: Sendable, Hashable, RawRepresentable {
                @frozen public struct ColorVolume: Sendable, Hashable {
                    public var green: Int32
                    public var blue: Int32
                    public var red: Int32
                    public init(green: Int32, blue: Int32, red: Int32) {
                        self.green = green
                        self.blue = blue
                        self.red = red
                    }
                    public static func == (a: ColorVolume, b: ColorVolume) -> Bool {
                        a.green == b.green && a.blue == b.blue && a.red == b.red
                    }
                    public func hash(into hasher: inout Hasher) {
                        hasher.combine(green)
                        hasher.combine(blue)
                        hasher.combine(red)
                    }
                    public var hashValue: Int {
                        var h = Hasher()
                        hash(into: &h)
                        return h.finalize()
                    }
                }
                @frozen public struct ColorPrimaries: Sendable, Hashable {
                    public var x: ColorVolume
                    public var y: ColorVolume
                    public init(x: ColorVolume, y: ColorVolume) {
                        self.x = x
                        self.y = y
                    }
                    public static func == (a: ColorPrimaries, b: ColorPrimaries) -> Bool { a.x == b.x && a.y == b.y }
                    public func hash(into hasher: inout Hasher) {
                        hasher.combine(x)
                        hasher.combine(y)
                    }
                    public var hashValue: Int {
                        var h = Hasher()
                        hash(into: &h)
                        return h.finalize()
                    }
                }
                public var colorPrimaries: ColorPrimaries?
                public var minimumLuminance: UInt32?
                public var maximumLuminance: UInt32?
                public var averageLuminance: UInt32?
                public init(colorPrimaries: ColorPrimaries? = nil, minimumLuminance: UInt32? = nil,
                            maximumLuminance: UInt32? = nil, averageLuminance: UInt32? = nil) {
                    self.colorPrimaries = colorPrimaries
                    self.minimumLuminance = minimumLuminance
                    self.maximumLuminance = maximumLuminance
                    self.averageLuminance = averageLuminance
                }

                public var rawValue: CMFormatDescription.Extensions.Value {
                    var b: [UInt8] = [0]
                    func u32(_ v: UInt32) { for s in stride(from: 0, to: 32, by: 8) { b.append(UInt8(truncatingIfNeeded: v >> UInt32(s))) } }
                    if let p = colorPrimaries {
                        b[0] |= 0x20
                        for v in [p.x.green, p.x.blue, p.x.red, p.y.green, p.y.blue, p.y.red] { u32(UInt32(bitPattern: v)) }
                    }
                    if let v = minimumLuminance { b[0] |= 0x10; u32(v) }
                    if let v = maximumLuminance { b[0] |= 0x08; u32(v) }
                    if let v = averageLuminance { b[0] |= 0x04; u32(v) }
                    return Value(b.withUnsafeBufferPointer { CFDataCreate(nil, $0.baseAddress, $0.count)! })
                }

                public init?(rawValue: CMFormatDescription.Extensions.Value) {
                    guard let d = _cmAsData(rawValue.propertyListRepresentation) else { return nil }
                    let n = CFDataGetLength(d)
                    guard n >= 1, let p = CFDataGetBytePtr(d) else { return nil }
                    var i = 1
                    func u32() -> UInt32? {
                        guard i + 4 <= n else { return nil }
                        var v: UInt32 = 0
                        for k in 0..<4 { v |= UInt32(p[i + k]) << UInt32(8 * k) }
                        i += 4
                        return v
                    }
                    let f = p[0]
                    if f & 0x20 != 0 {
                        var c: [Int32] = []
                        for _ in 0..<6 { guard let v = u32() else { return nil }; c.append(Int32(bitPattern: v)) }
                        colorPrimaries = ColorPrimaries(x: ColorVolume(green: c[0], blue: c[1], red: c[2]),
                                                        y: ColorVolume(green: c[3], blue: c[4], red: c[5]))
                    }
                    if f & 0x10 != 0 { guard let v = u32() else { return nil }; minimumLuminance = v }
                    if f & 0x08 != 0 { guard let v = u32() else { return nil }; maximumLuminance = v }
                    if f & 0x04 != 0 { guard let v = u32() else { return nil }; averageLuminance = v }
                }
            }

            public struct ProjectionKind: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let rectilinear = ProjectionKind(rawValue: _cmCFString("Rectilinear"))
    public static let equirectangular = ProjectionKind(rawValue: _cmCFString("Equirectangular"))
    public static let halfEquirectangular = ProjectionKind(rawValue: _cmCFString("HalfEquirectangular"))
    public static let parametricImmersive = ProjectionKind(rawValue: _cmCFString("ParametricImmersive"))
    public static let appleImmersiveVideo = ProjectionKind(rawValue: _cmCFString("AppleImmersiveVideo"))
            }
            public static func projectionKind(_ projectionKind: ProjectionKind) -> CMFormatDescription.Extensions.Value {
                Value(projectionKind.rawValue)
            }

            public struct ViewPackingKind: _CMObjectiveCBridgeableWithRawValue, @unchecked Sendable {
                public typealias RawValue = CFString
                public typealias _ObjectiveCType = CFString
                public var rawValue: CFString
                public init(rawValue: CFString) { self.rawValue = rawValue }
    public static let sideBySide = ViewPackingKind(rawValue: _cmCFString("SideBySide"))
    public static let overUnder = ViewPackingKind(rawValue: _cmCFString("OverUnder"))
            }
            public static func viewPackingKind(_ viewPackingKind: ViewPackingKind) -> CMFormatDescription.Extensions.Value {
                Value(viewPackingKind.rawValue)
            }
        }

        public init() { _base = [:] }
        public init(base: [CFString: CFPropertyList]?) { _base = base ?? [:] }

        public subscript(key: CMFormatDescription.Extensions.Key) -> CMFormatDescription.Extensions.Value? {
            get { _base[key.rawValue].map { Value($0) } }
            set { _base[key.rawValue] = newValue?.propertyListRepresentation }
        }

        public subscript(key: CFString) -> CFPropertyList? {
            get { _base[key] }
            set { _base[key] = newValue }
        }

        internal var _dictionary: CFDictionary { _cmDictionary(_base) }

        internal init(_ d: CFDictionary?) {
            _base = [:]
            if let d = d { for (k, v) in _cmPairs(d) { _base[k] = v } }
        }
    }
}

extension CMFormatDescription.Extensions.Value: Hashable {
    public static func == (lhs: CMFormatDescription.Extensions.Value, rhs: CMFormatDescription.Extensions.Value) -> Bool {
        CFEqual(lhs.propertyListRepresentation, rhs.propertyListRepresentation)
    }
    public func hash(into hasher: inout Hasher) { hasher.combine(CFHash(propertyListRepresentation)) }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension CMFormatDescription.Extensions: Collection {
    public struct Index: @unchecked Sendable {
        internal var _i: Dictionary<CFString, CFPropertyList>.Index
    }
    public var startIndex: CMFormatDescription.Extensions.Index { Index(_i: _base.startIndex) }
    public var endIndex: CMFormatDescription.Extensions.Index { Index(_i: _base.endIndex) }
    public subscript(position: CMFormatDescription.Extensions.Index) -> (key: CFString, value: CFPropertyList) {
        let e = _base[position._i]
        return (key: e.key, value: e.value)
    }
    public func index(after i: CMFormatDescription.Extensions.Index) -> CMFormatDescription.Extensions.Index {
        Index(_i: _base.index(after: i._i))
    }
    public typealias Element = (key: CFString, value: CFPropertyList)
    public typealias Indices = DefaultIndices<CMFormatDescription.Extensions>
    public typealias Iterator = IndexingIterator<CMFormatDescription.Extensions>
    public typealias SubSequence = Slice<CMFormatDescription.Extensions>
}

extension CMFormatDescription.Extensions.Index: Equatable {
    public static func == (lhs: CMFormatDescription.Extensions.Index, rhs: CMFormatDescription.Extensions.Index) -> Bool {
        lhs._i == rhs._i
    }
}

extension CMFormatDescription.Extensions.Index: Comparable {
    public static func < (lhs: CMFormatDescription.Extensions.Index, rhs: CMFormatDescription.Extensions.Index) -> Bool {
        lhs._i < rhs._i
    }
}

extension CMFormatDescription.Extensions.Index: Hashable {
    public func hash(into hasher: inout Hasher) { hasher.combine(_i) }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

extension CMFormatDescription.Extensions: Equatable {
    public static func == (lhs: CMFormatDescription.Extensions, rhs: CMFormatDescription.Extensions) -> Bool {
        CFEqual(lhs._dictionary, rhs._dictionary)
    }
}

extension CMFormatDescription.Extensions: Hashable {
    public func hash(into hasher: inout Hasher) {
        // independe da ordem do dicionário: soma dos hashes CF de cada par
        var acc: UInt = 0
        for (k, v) in _base { acc &+= CFHash(k) &* 31 &+ CFHash(v) }
        hasher.combine(acc)
    }
    public var hashValue: Int {
        var h = Hasher()
        hash(into: &h)
        return h.finalize()
    }
}

// ---------------------------------------------------------------- a trampolina dos inits

public protocol _CMFormatDescriptionInitTrampoline: _CMInitTrampoline where Self.T == CMFormatDescription {}

internal func _cmCriar(_ corpo: (UnsafeMutablePointer<CMFormatDescription?>) -> Int32) throws -> CMFormatDescription {
    var fd: CMFormatDescription?
    try _cmCheck(corpo(&fd))
    guard let f = fd else { throw _CMOSStatusError(status: _cmFormatDescriptionErrorInvalidParameter) }
    return f
}

extension _CMFormatDescriptionInitTrampoline {
    public init(mediaType: CMFormatDescription.MediaType, mediaSubType: CMFormatDescription.MediaSubType,
                extensions: CMFormatDescription.Extensions? = nil) throws {
        let f = try _cmCriar {
            CMFormatDescriptionCreate(nil, mediaType.rawValue, mediaSubType.rawValue, extensions?._dictionary, $0)
        }
        self.init(referencing: f)
    }
}

extension _CMFormatDescriptionInitTrampoline {
    public init(videoCodecType: CMFormatDescription.MediaSubType, width: Int, height: Int,
                extensions: CMFormatDescription.Extensions? = nil) throws {
        guard let w = Int32(exactly: width), let h = Int32(exactly: height) else {
            throw _CMOSStatusError(status: _cmFormatDescriptionErrorInvalidParameter)
        }
        let f = try _cmCriar { CMVideoFormatDescriptionCreate(nil, videoCodecType.rawValue, w, h, extensions?._dictionary, $0) }
        self.init(referencing: f)
    }
}

extension _CMFormatDescriptionInitTrampoline {
    public init(muxedStreamType: CMFormatDescription.MediaSubType, extensions: CMFormatDescription.Extensions? = nil) throws {
        let f = try _cmCriar { CMMuxedFormatDescriptionCreate(nil, muxedStreamType.rawValue, extensions?._dictionary, $0) }
        self.init(referencing: f)
    }
}

extension _CMFormatDescriptionInitTrampoline {
    public init(timeCodeFormatType: CMFormatDescription.MediaSubType, frameDuration: CMTime, frameQuanta: Int,
                flags: CMTimeCodeFormatDescription.TimeCode.Flag, extensions: CMFormatDescription.Extensions? = nil) throws {
        guard let q = UInt32(exactly: frameQuanta) else {
            throw _CMOSStatusError(status: _cmFormatDescriptionErrorInvalidParameter)
        }
        let f = try _cmCriar {
            CMTimeCodeFormatDescriptionCreate(nil, timeCodeFormatType.rawValue, frameDuration, q, flags.rawValue,
                                              extensions?._dictionary, $0)
        }
        self.init(referencing: f)
    }
}

internal func _cmListaDeDicionarios(_ l: [[String: CFPropertyList]]) -> CFArray {
    _cmArray(l.map { d in _cmDictionary(d.map { (_cmCFString($0.key), $0.value) }) as AnyObject })
}

extension _CMFormatDescriptionInitTrampoline {
    public init(metadataFormatType: CMFormatDescription.MediaSubType) throws {
        let f = try _cmCriar { CMMetadataFormatDescriptionCreateWithKeys(nil, metadataFormatType.rawValue, nil, $0) }
        self.init(referencing: f)
    }
    public init(boxedMetadataKeys: [[String: CFPropertyList]]) throws {
        let f = try _cmCriar {
            CMMetadataFormatDescriptionCreateWithKeys(nil, CMFormatDescription.MediaSubType.boxed.rawValue,
                                                      _cmListaDeDicionarios(boxedMetadataKeys), $0)
        }
        self.init(referencing: f)
    }
    public init(boxedMetadataSpecifications: [[String: CFPropertyList]]) throws {
        let f = try _cmCriar {
            CMMetadataFormatDescriptionCreateWithMetadataSpecifications(
                nil, CMFormatDescription.MediaSubType.boxed.rawValue, _cmListaDeDicionarios(boxedMetadataSpecifications), $0)
        }
        self.init(referencing: f)
    }
    public init(sourceMetadata: CMMetadataFormatDescription, otherSourceDescription: CMMetadataFormatDescription) throws {
        let f = try _cmCriar {
            CMMetadataFormatDescriptionCreateByMergingMetadataFormatDescriptions(nil, sourceMetadata,
                                                                                 otherSourceDescription, $0)
        }
        self.init(referencing: f)
    }
}

extension CMFormatDescription: _CMFormatDescriptionInitTrampoline {
    public typealias T = CMFormatDescription
}

// ---------------------------------------------------------------- MediaType e MediaSubType

extension CMFormatDescription {
    public struct MediaType: _CMFormatDescriptionFourCCConvertible, _CMNumericBridge, Sendable {
        public var rawValue: CMMediaType
        public init(rawValue: CMMediaType) { self.rawValue = rawValue }
        public typealias RawValue = UInt32
        public typealias _ObjectiveCType = CFNumber
    public static let video = MediaType(rawValue: 1986618469)
    public static let audio = MediaType(rawValue: 1936684398)
    public static let muxed = MediaType(rawValue: 1836415096)
    public static let text = MediaType(rawValue: 1952807028)
    public static let closedCaption = MediaType(rawValue: 1668047728)
    public static let subtitle = MediaType(rawValue: 1935832172)
    public static let timeCode = MediaType(rawValue: 1953325924)
    public static let metadata = MediaType(rawValue: 1835365473)
    public static let taggedBufferGroup = MediaType(rawValue: 1952606066)
    }
}

extension CMFormatDescription {
    public struct MediaSubType: _CMFormatDescriptionFourCCConvertible, _CMNumericBridge, Sendable {
        public var rawValue: FourCharCode
        public init(rawValue: FourCharCode) { self.rawValue = rawValue }
        public typealias RawValue = UInt32
        public typealias _ObjectiveCType = CFNumber
    public static let linearPCM = MediaSubType(rawValue: 1819304813)
    public static let ac3 = MediaSubType(rawValue: 1633889587)
    public static let iec60958AC3 = MediaSubType(rawValue: 1667326771)
    public static let appleIMA4 = MediaSubType(rawValue: 1768775988)
    public static let mpeg4AAC = MediaSubType(rawValue: 1633772320)
    public static let mpeg4CELP = MediaSubType(rawValue: 1667591280)
    public static let mpeg4HVXC = MediaSubType(rawValue: 1752594531)
    public static let mpeg4TwinVQ = MediaSubType(rawValue: 1953986161)
    public static let mace3 = MediaSubType(rawValue: 1296122675)
    public static let mace6 = MediaSubType(rawValue: 1296122678)
    public static let uLaw = MediaSubType(rawValue: 1970037111)
    public static let aLaw = MediaSubType(rawValue: 1634492791)
    public static let qDesign = MediaSubType(rawValue: 1363430723)
    public static let qDesign2 = MediaSubType(rawValue: 1363430706)
    public static let qualcomm = MediaSubType(rawValue: 1365470320)
    public static let mpegLayer1 = MediaSubType(rawValue: 778924081)
    public static let mpegLayer2 = MediaSubType(rawValue: 778924082)
    public static let mpegLayer3 = MediaSubType(rawValue: 778924083)
    public static let timeCode = MediaSubType(rawValue: 1953066341)
    public static let midiStream = MediaSubType(rawValue: 1835623529)
    public static let parameterValueStream = MediaSubType(rawValue: 1634760307)
    public static let appleLossless = MediaSubType(rawValue: 1634492771)
    public static let mpeg4AAC_HE = MediaSubType(rawValue: 1633772392)
    public static let mpeg4AAC_LD = MediaSubType(rawValue: 1633772396)
    public static let mpeg4AAC_ELD = MediaSubType(rawValue: 1633772389)
    public static let mpeg4AAC_ELD_SBR = MediaSubType(rawValue: 1633772390)
    public static let mpeg4AAC_ELD_V2 = MediaSubType(rawValue: 1633772391)
    public static let mpeg4AAC_HE_V2 = MediaSubType(rawValue: 1633772400)
    public static let mpeg4AAC_Spatial = MediaSubType(rawValue: 1633772403)
    public static let mpegD_USAC = MediaSubType(rawValue: 1970495843)
    public static let amr = MediaSubType(rawValue: 1935764850)
    public static let amr_WB = MediaSubType(rawValue: 1935767394)
    public static let audible = MediaSubType(rawValue: 1096107074)
    public static let iLBC = MediaSubType(rawValue: 1768710755)
    public static let dviIntelIMA = MediaSubType(rawValue: 1836253201)
    public static let microsoftGSM = MediaSubType(rawValue: 1836253233)
    public static let aes3 = MediaSubType(rawValue: 1634038579)
    public static let enhancedAC3 = MediaSubType(rawValue: 1700998451)
    public static let flac = MediaSubType(rawValue: 1718378851)
    public static let opus = MediaSubType(rawValue: 1869641075)
    public static let aacLCProtected = MediaSubType(rawValue: 1885430115)
    public static let aacAudibleProtected = MediaSubType(rawValue: 1633771875)
    public static let pixelFormat_32ARGB = MediaSubType(rawValue: 32)
    public static let pixelFormat_32BGRA = MediaSubType(rawValue: 1111970369)
    public static let pixelFormat_24RGB = MediaSubType(rawValue: 24)
    public static let pixelFormat_16BE555 = MediaSubType(rawValue: 16)
    public static let pixelFormat_16BE565 = MediaSubType(rawValue: 1110783541)
    public static let pixelFormat_16LE555 = MediaSubType(rawValue: 1278555445)
    public static let pixelFormat_16LE565 = MediaSubType(rawValue: 1278555701)
    public static let pixelFormat_16LE5551 = MediaSubType(rawValue: 892679473)
    public static let pixelFormat_422YpCbCr8 = MediaSubType(rawValue: 846624121)
    public static let pixelFormat_422YpCbCr8_yuvs = MediaSubType(rawValue: 2037741171)
    public static let pixelFormat_444YpCbCr8 = MediaSubType(rawValue: 1983066168)
    public static let pixelFormat_4444YpCbCrA8 = MediaSubType(rawValue: 1983131704)
    public static let pixelFormat_422YpCbCr16 = MediaSubType(rawValue: 1983000886)
    public static let pixelFormat_422YpCbCr10 = MediaSubType(rawValue: 1983000880)
    public static let pixelFormat_444YpCbCr10 = MediaSubType(rawValue: 1983131952)
    public static let pixelFormat_8IndexedGray_WhiteIsZero = MediaSubType(rawValue: 40)
    public static let animation = MediaSubType(rawValue: 1919706400)
    public static let cinepak = MediaSubType(rawValue: 1668704612)
    public static let jpeg = MediaSubType(rawValue: 1785750887)
    public static let jpeg_OpenDML = MediaSubType(rawValue: 1684890161)
    public static let sorensonVideo = MediaSubType(rawValue: 1398165809)
    public static let sorensonVideo3 = MediaSubType(rawValue: 1398165811)
    public static let h263 = MediaSubType(rawValue: 1748121139)
    public static let h264 = MediaSubType(rawValue: 1635148593)
    public static let hevc = MediaSubType(rawValue: 1752589105)
    public static let hevcWithAlpha = MediaSubType(rawValue: 1836415073)
    public static let mpeg4Video = MediaSubType(rawValue: 1836070006)
    public static let mpeg2Video = MediaSubType(rawValue: 1836069494)
    public static let mpeg1Video = MediaSubType(rawValue: 1836069238)
    public static let dvcNTSC = MediaSubType(rawValue: 1685480224)
    public static let dvcPAL = MediaSubType(rawValue: 1685480304)
    public static let dvcProPAL = MediaSubType(rawValue: 1685483632)
    public static let dvcPro50NTSC = MediaSubType(rawValue: 1685468526)
    public static let dvcPro50PAL = MediaSubType(rawValue: 1685468528)
    public static let dvcPROHD720p60 = MediaSubType(rawValue: 1685481584)
    public static let dvcPROHD720p50 = MediaSubType(rawValue: 1685481585)
    public static let dvcPROHD1080i60 = MediaSubType(rawValue: 1685481526)
    public static let dvcPROHD1080i50 = MediaSubType(rawValue: 1685481525)
    public static let dvcPROHD1080p30 = MediaSubType(rawValue: 1685481523)
    public static let dvcPROHD1080p25 = MediaSubType(rawValue: 1685481522)
    public static let proRes4444XQ = MediaSubType(rawValue: 1634743416)
    public static let proRes4444 = MediaSubType(rawValue: 1634743400)
    public static let proRes422HQ = MediaSubType(rawValue: 1634755432)
    public static let proRes422 = MediaSubType(rawValue: 1634755438)
    public static let proRes422LT = MediaSubType(rawValue: 1634755443)
    public static let proRes422Proxy = MediaSubType(rawValue: 1634755439)
    public static let proResRAW = MediaSubType(rawValue: 1634759278)
    public static let proResRAWHQ = MediaSubType(rawValue: 1634759272)
    public static let mpeg1System = MediaSubType(rawValue: 1836069235)
    public static let mpeg2Transport = MediaSubType(rawValue: 1836069492)
    public static let mpeg2Program = MediaSubType(rawValue: 1836069488)
    public static let dv = MediaSubType(rawValue: 1685463072)
    public static let embeddedDeviceScreenRecording = MediaSubType(rawValue: 1769173536)
    public static let cea608 = MediaSubType(rawValue: 1664495672)
    public static let cea708 = MediaSubType(rawValue: 1664561208)
    public static let atsc = MediaSubType(rawValue: 1635017571)
    public static let qt = MediaSubType(rawValue: 1952807028)
    public static let mobile3GPP = MediaSubType(rawValue: 1954034535)
    public static let webVTT = MediaSubType(rawValue: 2004251764)
    public static let timeCode32 = MediaSubType(rawValue: 1953325924)
    public static let timeCode64 = MediaSubType(rawValue: 1952658996)
    public static let counter32 = MediaSubType(rawValue: 1668166450)
    public static let counter64 = MediaSubType(rawValue: 1668167220)
    public static let icy = MediaSubType(rawValue: 1768126752)
    public static let id3 = MediaSubType(rawValue: 1768174368)
    public static let boxed = MediaSubType(rawValue: 1835360888)
    public static let emsg = MediaSubType(rawValue: 1701671783)
    public static let tbgr = MediaSubType(rawValue: 1952606066)
    }
}

// ---------------------------------------------------------------- consultas

extension CMFormatDescription {
    public static var typeID: CFTypeID { CMFormatDescriptionGetTypeID() }
}

extension CMFormatDescription {
    public func equalTo(_ otherFormatDescription: CMFormatDescription,
                        extensionKeysToIgnore: [CMFormatDescription.Extensions.Key] = [],
                        sampleDescriptionExtensionAtomKeysToIgnore: [String] = []) -> Bool {
        if extensionKeysToIgnore.isEmpty && sampleDescriptionExtensionAtomKeysToIgnore.isEmpty {
            return CMFormatDescriptionEqual(self, otherFormatDescription)
        }
        let k: CFTypeRef? = extensionKeysToIgnore.isEmpty ? nil : _cmArray(extensionKeysToIgnore.map { $0.rawValue })
        let a: CFTypeRef? = sampleDescriptionExtensionAtomKeysToIgnore.isEmpty
            ? nil : _cmArray(sampleDescriptionExtensionAtomKeysToIgnore.map { _cmCFString($0) })
        return CMFormatDescriptionEqualIgnoringExtensionKeys(self, otherFormatDescription, k, a)
    }
    public var mediaType: CMFormatDescription.MediaType { MediaType(rawValue: CMFormatDescriptionGetMediaType(self)) }
    public var mediaSubType: CMFormatDescription.MediaSubType {
        MediaSubType(rawValue: CMFormatDescriptionGetMediaSubType(self))
    }
    public var extensions: CMFormatDescription.Extensions { Extensions(CMFormatDescriptionGetExtensions(self)) }
}

extension CMFormatDescription {
    public static func == (lhs: CMFormatDescription, rhs: CMFormatDescription) -> Bool {
        CMFormatDescriptionEqual(lhs, rhs)
    }
}

extension CMFormatDescription {
    public struct EqualityMask: OptionSet, Sendable {
        public let rawValue: CMAudioFormatDescriptionMask
        public init(rawValue: CMAudioFormatDescriptionMask) { self.rawValue = rawValue }
    public static let streamBasicDescription = EqualityMask(rawValue: 1)
    public static let magicCookie = EqualityMask(rawValue: 2)
    public static let channelLayout = EqualityMask(rawValue: 4)
    public static let extensions = EqualityMask(rawValue: 8)
    public static let all = EqualityMask(rawValue: 15)
        public typealias ArrayLiteralElement = CMFormatDescription.EqualityMask
        public typealias Element = CMFormatDescription.EqualityMask
        public typealias RawValue = CMAudioFormatDescriptionMask
    }

    public func equalTo(_ otherFormatDescription: CMAudioFormatDescription,
                        equalityMask: CMFormatDescription.EqualityMask = .all)
        -> (Bool, equalityMask: CMFormatDescription.EqualityMask) {
        var m: CMAudioFormatDescriptionMask = 0
        let r = CMAudioFormatDescriptionEqual(self, otherFormatDescription, equalityMask.rawValue, &m)
        return (r, equalityMask: EqualityMask(rawValue: m))
    }
}

extension CMFormatDescription {
    public var dimensions: CMVideoDimensions { CMVideoFormatDescriptionGetDimensions(self) }
    public func presentationDimensions(usePixelAspectRatio: Bool = true, useCleanAperture: Bool = true) -> CGSize {
        CMVideoFormatDescriptionGetPresentationDimensions(self, usePixelAspectRatio, useCleanAperture)
    }
    public func cleanAperture(originIsAtTopLeft: Bool) -> CGRect {
        CMVideoFormatDescriptionGetCleanAperture(self, originIsAtTopLeft)
    }
    public static var extensionKeysCommonWithImageBuffers: [CMFormatDescription.Extensions.Key] {
        _cmElements(CMVideoFormatDescriptionGetExtensionKeysCommonWithImageBuffers()).compactMap {
            _cmAsString($0).map { Extensions.Key(rawValue: $0) }
        }
    }
}

extension CMFormatDescription {
    public func displayFlags() throws -> CMFormatDescription.Extensions.Value.TextDisplayFlags {
        var f: CMTextDisplayFlags = 0
        try _cmCheck(CMTextFormatDescriptionGetDisplayFlags(self, &f))
        return .init(rawValue: f)
    }
    public func justification() throws -> (horizontal: CMFormatDescription.Extensions.Value.TextJustification,
                                           vertical: CMFormatDescription.Extensions.Value.TextJustification) {
        var h: CMTextJustificationValue = 0
        var v: CMTextJustificationValue = 0
        try _cmCheck(CMTextFormatDescriptionGetJustification(self, &h, &v))
        return (horizontal: .init(rawValue: h), vertical: .init(rawValue: v))
    }
    public func defaultTextBox(originIsAtTopLeft: Bool, heightOfTextTrack: CGFloat) throws -> CGRect {
        var r = CGRect()
        try _cmCheck(CMTextFormatDescriptionGetDefaultTextBox(self, originIsAtTopLeft, heightOfTextTrack, &r))
        return r
    }
    public func defaultStyle() throws -> (localFontID: Int, bold: Bool, italic: Bool, underline: Bool, fontSize: CGFloat,
                                          colorComponents: [CGFloat]) {
        var id: UInt16 = 0
        var b = DarwinBoolean(false)
        var i = DarwinBoolean(false)
        var u = DarwinBoolean(false)
        var tam: CGFloat = 0
        var cor = [CGFloat](repeating: 0, count: 4)
        let st = cor.withUnsafeMutableBufferPointer {
            CMTextFormatDescriptionGetDefaultStyle(self, &id, &b, &i, &u, &tam, $0.baseAddress)
        }
        try _cmCheck(st)
        return (localFontID: Int(id), bold: b.boolValue, italic: i.boolValue, underline: u.boolValue, fontSize: tam, colorComponents: cor)
    }
    public func fontName(localFontID: Int) throws -> String {
        guard let id = UInt16(exactly: localFontID) else {
            throw _CMOSStatusError(status: _cmFormatDescriptionErrorInvalidParameter)
        }
        var nome: Unmanaged<CFString>?
        let st = CMTextFormatDescriptionGetFontName(self, id, &nome)
        try _cmCheck(st)
        guard let n = nome else { throw _CMOSStatusError(status: _cmFormatDescriptionErrorValueNotAvailable) }
        return _cmString(n.takeUnretainedValue())
    }
}

extension CMFormatDescription {
    public struct TimeCode: Sendable {
        public struct Flag: OptionSet, Sendable {
            public let rawValue: UInt32
            public init(rawValue: UInt32) { self.rawValue = rawValue }
    public static let dropFrame = Flag(rawValue: 1)
    public static let twentyFourHourMax = Flag(rawValue: 2)
    public static let negTimesOK = Flag(rawValue: 4)
            public typealias ArrayLiteralElement = CMFormatDescription.TimeCode.Flag
            public typealias Element = CMFormatDescription.TimeCode.Flag
            public typealias RawValue = UInt32
        }
    }
    public var frameDuration: CMTime { CMTimeCodeFormatDescriptionGetFrameDuration(self) }
    public var frameQuanta: UInt32 { CMTimeCodeFormatDescriptionGetFrameQuanta(self) }
    public var timeCodeFlags: CMFormatDescription.TimeCode.Flag {
        TimeCode.Flag(rawValue: CMTimeCodeFormatDescriptionGetTimeCodeFlags(self))
    }
}

extension CMFormatDescription {
    public func keyWithLocalID(_ localKeyID: OSType) -> [String: CFPropertyList]? {
        guard let d = CMMetadataFormatDescriptionGetKeyWithLocalID(self, localKeyID) else { return nil }
        var out: [String: CFPropertyList] = [:]
        for (k, v) in _cmPairs(d) { out[_cmString(k)] = v }
        return out
    }
    public var identifiers: [String] {
        guard let a = CMMetadataFormatDescriptionGetIdentifiers(self) else { return [] }
        return _cmElements(a).compactMap { _cmAsString($0).map(_cmString) }
    }
}
