// mOS — overlay Swift do CMTag (onda 8 da cobertura do SDK): as classes CMTag e CMTypedTag, CMTypedTag.Category com
// as categorias do CMTag.h, os atalhos CMTag.mediaType(_:)... e os filtros de Sequence, com as assinaturas do
// .swiftinterface da Apple para os nomes mangled ($s9CoreMedia5CMTagC..., $s9CoreMedia10CMTypedTagC...) saírem iguais.
// Por baixo, a struct C __CMTag e as funções CMTag*/CMTagCollection* do libSystem (cm_tag.c), declaradas em
// include/CoreMedia_onda8.h.
import CoreFoundation

// ---------------------------------------------------------------- CMTag

public class CMTag: Equatable, CustomStringConvertible, @unchecked Sendable {
    public typealias RawCategory = FourCharCode

    public enum Value: Sendable, Equatable {
        case int64(Int64)
        case float64(Float64)
        case osType(OSType)
        case flags(UInt64)
    }

    public final let rawCategory: RawCategory
    public final let rawTagValue: Value

    public init(rawCategory: RawCategory, rawTagValue: Value) {
        self.rawCategory = rawCategory
        self.rawTagValue = rawTagValue
    }

    /// o valor tipado, só se a etiqueta é da categoria pedida e o valor cabe no tipo dela
    public func value<T>(onlyIfMatching category: CMTypedTag<T>.Category) -> T? where T: Sendable {
        guard rawCategory == category.rawCategory else { return nil }
        return category.value(for: rawTagValue)
    }

    public static func == (lhs: CMTag, rhs: CMTag) -> Bool {
        lhs.rawCategory == rhs.rawCategory && lhs.rawTagValue == rhs.rawTagValue
    }

    /// o mesmo texto do CMTagCopyDescription
    public var description: String {
        _cmString(CMTagCopyDescription(nil, _cmTagC(self)))
    }
}

/// a struct C de uma etiqueta Swift (o dataType sai do caso do valor)
internal func _cmTagC(_ t: CMTag) -> __CMTag {
    switch t.rawTagValue {
    case .int64(let v):
        return __CMTag(category: CMTagCategory(rawValue: t.rawCategory)!, dataType: .sInt64,
                       value: CMTagValue(bitPattern: v))
    case .float64(let v):
        return __CMTag(category: CMTagCategory(rawValue: t.rawCategory)!, dataType: .float64, value: v.bitPattern)
    case .osType(let v):
        return __CMTag(category: CMTagCategory(rawValue: t.rawCategory)!, dataType: .osType, value: CMTagValue(v))
    case .flags(let v):
        return __CMTag(category: CMTagCategory(rawValue: t.rawCategory)!, dataType: .flags, value: v)
    }
}

/// a etiqueta Swift de uma struct C; dataType inválido não vira etiqueta
internal func _cmTagSwift(_ t: __CMTag) -> CMTag? {
    let v: CMTag.Value
    switch t.dataType {
    case .sInt64: v = .int64(Int64(bitPattern: t.value))
    case .float64: v = .float64(Float64(bitPattern: t.value))
    case .osType: v = .osType(OSType(truncatingIfNeeded: t.value))
    case .flags: v = .flags(t.value)
    default: return nil
    }
    return CMTag(rawCategory: t.category.rawValue, rawTagValue: v)
}

/// a CMTagCollection de uma lista de etiquetas Swift
internal func _cmTagCollection(_ tags: [CMTag]) -> CMTagCollection? {
    var c = tags.map(_cmTagC)
    var out: CMTagCollection?
    let st = c.withUnsafeMutableBufferPointer { CMTagCollectionCreate(nil, $0.baseAddress, $0.count, &out) }
    return st == 0 ? out : nil
}

/// as etiquetas Swift de uma CMTagCollection
internal func _cmTags(_ tc: CMTagCollection) -> [CMTag] {
    let n = CMTagCollectionGetCount(tc)
    if n <= 0 { return [] }
    var buf = [__CMTag](repeating: __CMTag(category: .undefined, dataType: .invalid, value: 0), count: n)
    var copiadas: CMItemCount = 0
    let st = buf.withUnsafeMutableBufferPointer { CMTagCollectionGetTags(tc, $0.baseAddress!, n, &copiadas) }
    if st != 0 { return [] }
    return buf.prefix(copiadas).compactMap(_cmTagSwift)
}

// ---------------------------------------------------------------- CMTypedTag

public class CMTypedTag<TypedValue>: CMTag, @unchecked Sendable where TypedValue: Sendable {
    public struct Category: Sendable {
        public let rawCategory: CMTypedTag<TypedValue>.RawCategory
        internal let _valor: @Sendable (CMTag.Value) -> TypedValue?
        internal let _etiqueta: @Sendable (TypedValue) -> CMTag.Value

        public func value(for tagValue: CMTag.Value) -> TypedValue? { _valor(tagValue) }

        public func tagValue(for value: TypedValue) -> CMTag.Value { _etiqueta(value) }

        public init(rawCategory: CMTypedTag<TypedValue>.RawCategory,
                    valueForTagValue: @escaping @Sendable (CMTag.Value) -> TypedValue?,
                    tagValueForValue: @escaping @Sendable (TypedValue) -> CMTag.Value) {
            self.rawCategory = rawCategory
            _valor = valueForTagValue
            _etiqueta = tagValueForValue
        }
    }

    public final let category: Category

    public var value: TypedValue {
        // a etiqueta foi feita pela categoria (ou pelo init cru, que só aceita valor que a categoria lê)
        category.value(for: rawTagValue)!
    }

    public init(category: Category, value: TypedValue) {
        self.category = category
        super.init(rawCategory: category.rawCategory, rawTagValue: category.tagValue(for: value))
    }

    /// o init cru herdado de CMTag: a categoria converte pelo próprio tipo do valor (Int64, Float64, OSType ou
    /// UInt64 e os tipos com rawValue de um deles); um valor que não cabe em TypedValue para com erro de programação,
    /// como no macOS
    @usableFromInline
    internal override init(rawCategory: RawCategory, rawTagValue: Value) {
        let cat = Category(rawCategory: rawCategory,
                           valueForTagValue: { _cmTypedValue($0) },
                           tagValueForValue: { _cmTagValueOf($0) ?? rawTagValue })
        precondition(cat.value(for: rawTagValue) != nil,
                     "CMTypedTag<\(TypedValue.self)>: o valor da etiqueta não é do tipo da categoria")
        self.category = cat
        super.init(rawCategory: rawCategory, rawTagValue: rawTagValue)
    }
}

/// o valor cru da etiqueta no tipo pedido (direto ou pelo rawValue)
internal func _cmTypedValue<T>(_ v: CMTag.Value) -> T? {
    let cru: Any
    switch v {
    case .int64(let x): cru = x
    case .float64(let x): cru = x
    case .osType(let x): cru = x
    case .flags(let x): cru = x
    }
    if let t = cru as? T { return t }
    switch T.self {
    case let r as CMFormatDescription.MediaType.Type:
        if case .osType(let x) = v { return r.init(rawValue: x) as? T }
    case let r as CMFormatDescription.MediaSubType.Type:
        if case .osType(let x) = v { return r.init(rawValue: x) as? T }
    case let r as CMPackingType.Type:
        if case .osType(let x) = v { return r.init(rawValue: UInt64(x)) as? T }
    case let r as CMProjectionType.Type:
        if case .osType(let x) = v { return r.init(rawValue: UInt64(x)) as? T }
    case let r as CMStereoViewComponents.Type:
        if case .flags(let x) = v { return r.init(rawValue: x) as? T }
    case let r as CMStereoViewInterpretationOptions.Type:
        if case .flags(let x) = v { return r.init(rawValue: x) as? T }
    default: break
    }
    return nil
}

/// o valor de etiqueta de um valor Swift (o inverso de _cmTypedValue)
internal func _cmTagValueOf<T>(_ x: T) -> CMTag.Value? {
    switch x {
    case let v as Int64: return .int64(v)
    case let v as Float64: return .float64(v)
    case let v as OSType: return .osType(v)
    case let v as UInt64: return .flags(v)
    case let v as Int32: return .int64(Int64(v))
    case let v as CMFormatDescription.MediaType: return .osType(v.rawValue)
    case let v as CMFormatDescription.MediaSubType: return .osType(v.rawValue)
    case let v as CMPackingType: return .osType(OSType(truncatingIfNeeded: v.rawValue))
    case let v as CMProjectionType: return .osType(OSType(truncatingIfNeeded: v.rawValue))
    case let v as CMStereoViewComponents: return .flags(v.rawValue)
    case let v as CMStereoViewInterpretationOptions: return .flags(v.rawValue)
    default: return nil
    }
}

// ---------------------------------------------------------------- as categorias do CMTag.h

internal func _cmCategoriaOSType<T: Sendable>(_ raw: CMTagCategory, _ de: @escaping @Sendable (OSType) -> T,
                                                _ para: @escaping @Sendable (T) -> OSType)
    -> CMTypedTag<T>.Category {
    CMTypedTag<T>.Category(rawCategory: raw.rawValue,
                           valueForTagValue: { if case .osType(let v) = $0 { return de(v) }; return nil },
                           tagValueForValue: { .osType(para($0)) })
}

internal func _cmCategoriaInt64<T: Sendable>(_ raw: CMTagCategory, _ de: @escaping @Sendable (Int64) -> T?,
                                               _ para: @escaping @Sendable (T) -> Int64)
    -> CMTypedTag<T>.Category {
    CMTypedTag<T>.Category(rawCategory: raw.rawValue,
                           valueForTagValue: { if case .int64(let v) = $0 { return de(v) }; return nil },
                           tagValueForValue: { .int64(para($0)) })
}

internal func _cmCategoriaFlags<T: Sendable>(_ raw: CMTagCategory, _ de: @escaping @Sendable (UInt64) -> T,
                                               _ para: @escaping @Sendable (T) -> UInt64)
    -> CMTypedTag<T>.Category {
    CMTypedTag<T>.Category(rawCategory: raw.rawValue,
                           valueForTagValue: { if case .flags(let v) = $0 { return de(v) }; return nil },
                           tagValueForValue: { .flags(para($0)) })
}

extension CMTypedTag.Category {
    public static var mediaType: CMTypedTag<CMFormatDescription.MediaType>.Category {
        _cmCategoriaOSType(.mediaType, { CMFormatDescription.MediaType(rawValue: $0) }, { $0.rawValue })
    }

    public static var mediaSubType: CMTypedTag<CMFormatDescription.MediaSubType>.Category {
        _cmCategoriaOSType(.mediaSubType, { CMFormatDescription.MediaSubType(rawValue: $0) }, { $0.rawValue })
    }

    public static var trackID: CMTypedTag<CMPersistentTrackID>.Category {
        _cmCategoriaInt64(.trackID, { CMPersistentTrackID(exactly: $0) }, { Int64($0) })
    }

    public static var channelID: CMTypedTag<Int64>.Category {
        _cmCategoriaInt64(.channelID, { $0 }, { $0 })
    }

    public static var videoLayerID: CMTypedTag<Int64>.Category {
        _cmCategoriaInt64(.videoLayerID, { $0 }, { $0 })
    }

    public static var pixelFormat: CMTypedTag<OSType>.Category {
        _cmCategoriaOSType(.pixelFormat, { $0 }, { $0 })
    }

    public static var packingType: CMTypedTag<CMPackingType>.Category {
        _cmCategoriaOSType(.packingType, { CMPackingType(rawValue: UInt64($0))! },
                           { OSType(truncatingIfNeeded: $0.rawValue) })
    }

    public static var projectionType: CMTypedTag<CMProjectionType>.Category {
        _cmCategoriaOSType(.projectionType, { CMProjectionType(rawValue: UInt64($0))! },
                           { OSType(truncatingIfNeeded: $0.rawValue) })
    }

    public static var stereoView: CMTypedTag<CMStereoViewComponents>.Category {
        _cmCategoriaFlags(.stereoView, { CMStereoViewComponents(rawValue: $0) }, { $0.rawValue })
    }

    public static var stereoViewInterpretation: CMTypedTag<CMStereoViewInterpretationOptions>.Category {
        _cmCategoriaFlags(.stereoViewInterpretation, { CMStereoViewInterpretationOptions(rawValue: $0) },
                          { $0.rawValue })
    }
}

extension CMTag {
    public static func mediaType(_ value: CMFormatDescription.MediaType) -> CMTypedTag<CMFormatDescription.MediaType> {
        CMTypedTag(category: .mediaType, value: value)
    }

    public static func mediaSubType(_ value: CMFormatDescription.MediaSubType)
        -> CMTypedTag<CMFormatDescription.MediaSubType> {
        CMTypedTag(category: .mediaSubType, value: value)
    }

    public static func trackID(_ value: CMPersistentTrackID) -> CMTypedTag<CMPersistentTrackID> {
        CMTypedTag(category: .trackID, value: value)
    }

    public static func channelID(_ value: Int64) -> CMTypedTag<Int64> {
        CMTypedTag(category: .channelID, value: value)
    }

    public static func videoLayerID(_ value: Int64) -> CMTypedTag<Int64> {
        CMTypedTag(category: .videoLayerID, value: value)
    }

    public static func pixelFormat(_ value: OSType) -> CMTypedTag<OSType> {
        CMTypedTag(category: .pixelFormat, value: value)
    }

    public static func packingType(_ value: CMPackingType) -> CMTypedTag<CMPackingType> {
        CMTypedTag(category: .packingType, value: value)
    }

    public static func projectionType(_ value: CMProjectionType) -> CMTypedTag<CMProjectionType> {
        CMTypedTag(category: .projectionType, value: value)
    }

    public static func stereoView(_ value: CMStereoViewComponents) -> CMTypedTag<CMStereoViewComponents> {
        CMTypedTag(category: .stereoView, value: value)
    }

    public static func stereoViewInterpretation(_ value: CMStereoViewInterpretationOptions)
        -> CMTypedTag<CMStereoViewInterpretationOptions> {
        CMTypedTag(category: .stereoViewInterpretation, value: value)
    }
}

extension Sequence where Self.Element: CMTag {
    public func filter<T>(matchingCategory category: CMTypedTag<T>.Category) -> [CMTypedTag<T>] where T: Sendable {
        compactMap { t in
            guard let v = t.value(onlyIfMatching: category) else { return nil }
            return (t as CMTag) as? CMTypedTag<T> ?? CMTypedTag(category: category, value: v)
        }
    }

    public func firstValue<T>(matchingCategory category: CMTypedTag<T>.Category) -> T? where T: Sendable {
        for t in self {
            if let v = t.value(onlyIfMatching: category) { return v }
        }
        return nil
    }

    public func first<T>(matchingCategory category: CMTypedTag<T>.Category) -> CMTypedTag<T>? where T: Sendable {
        for t in self {
            if let v = t.value(onlyIfMatching: category) {
                return (t as CMTag) as? CMTypedTag<T> ?? CMTypedTag(category: category, value: v)
            }
        }
        return nil
    }
}

// ---------------------------------------------------------------- CMTagCategory como FourCC

extension CMTagCategory: _CMFormatDescriptionFourCCConvertible, _CMNumericBridge {
    public typealias _ObjectiveCType = CFNumber
}
