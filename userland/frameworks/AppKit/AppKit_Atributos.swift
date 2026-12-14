// mOS — o escopo AppKit do AttributedString (attributedString.appKit.font, .foregroundColor...), com as declarações
// do AppKit.swiftinterface do SDK: os nomes das chaves são os de NSAttributedString.Key e os valores que são objetos
// NSSecureCoding se codificam pelo NSKeyedArchiver, como no Foundation do macOS.

import Foundation

extension AttributeScopes {
    public var appKit: AppKitAttributes.Type { AppKitAttributes.self }

    /// Os atributos de texto do AppKit para AttributedString (attributedString.appKit.foregroundColor = .red). Os nomes
    /// são os das chaves NSAttributedString.Key (NSFontAttributeName = "NSFont"...). Ficam de fora adaptiveImageGlyph
    /// (AttributedString.AdaptiveImageGlyph do CoreText) e accessibility (AccessibilityAttributes): os tipos não
    /// existem nos módulos do mOS.
    public struct AppKitAttributes: AttributeScope {
        public let font: FontAttribute
        public let paragraphStyle: ParagraphStyleAttribute
        public let foregroundColor: ForegroundColorAttribute
        public let backgroundColor: BackgroundColorAttribute
        public let ligature: LigatureAttribute
        public let kern: KernAttribute
        public let tracking: TrackingAttribute
        public let strikethroughStyle: StrikethroughStyleAttribute
        public let underlineStyle: UnderlineStyleAttribute
        public let strokeColor: StrokeColorAttribute
        public let strokeWidth: StrokeWidthAttribute
        public let shadow: ShadowAttribute
        public let textEffect: TextEffectAttribute
        public let attachment: AttachmentAttribute
        public let baselineOffset: BaselineOffsetAttribute
        public let underlineColor: UnderlineColorAttribute
        public let strikethroughColor: StrikethroughColorAttribute
        public let obliqueness: ObliquenessAttribute
        public let expansion: ExpansionAttribute
        public let toolTip: ToolTipAttribute
        public let markedClauseSegment: MarkedClauseSegmentAttribute
        public let superscript: SuperscriptAttribute
        public let textAlternatives: TextAlternativesAttribute
        public let glyphInfo: GlyphInfoAttribute
        public let cursor: CursorAttribute
        public let foundation: FoundationAttributes
    }
}

/// Codificação dos valores que são objetos NSSecureCoding (NSColor, NSFont, NSParagraphStyle...): como no Foundation do
/// macOS, o valor vai como o Data de NSKeyedArchiver.archivedData(withRootObject:requiringSecureCoding: true) e volta
/// por NSKeyedUnarchiver.unarchivedObject(ofClass:from:) (as duas pontas em AppKit_overlay.c).
internal enum _AKArquivo {
    static func encode(_ value: AnyObject, to encoder: any Encoder) throws {
        guard let d = __mos_ak_arquivar(value) else {
            throw EncodingError.invalidValue(value, EncodingError.Context(codingPath: encoder.codingPath,
                debugDescription: "NSKeyedArchiver não arquivou o valor"))
        }
        var c = encoder.singleValueContainer()
        try c.encode(Data(bytes: d.bytes, count: Int(d.length)))
    }
    static func decode<T: AnyObject>(_ type: T.Type, from decoder: any Decoder) throws -> T {
        let c = try decoder.singleValueContainer()
        let data = try c.decode(Data.self)
        guard let v = __mos_ak_desarquivar(data._bridgeToObjectiveC(), type) as? T else {
            throw DecodingError.dataCorruptedError(in: c, debugDescription: "NSKeyedUnarchiver não devolveu \(T.self)")
        }
        return v
    }
}

extension NSUnderlineStyle: Hashable {}
// o importador só dá Equatable ao swift_wrapper de NSString (rawValue NSString, sem a ponte para String)
extension NSTextEffectStyle: Hashable {}

extension AttributeScopes.AppKitAttributes {
    @frozen public enum FontAttribute: CodableAttributedStringKey {
        public typealias Value = NSFont
        public static let name = "NSFont"
        public static func encode(_ value: NSFont, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSFont { try _AKArquivo.decode(NSFont.self, from: decoder) }
    }
    @frozen public enum ParagraphStyleAttribute: CodableAttributedStringKey {
        public typealias Value = NSParagraphStyle
        public static let name = "NSParagraphStyle"
        public static func encode(_ value: NSParagraphStyle, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSParagraphStyle { try _AKArquivo.decode(NSParagraphStyle.self, from: decoder) }
    }
    @frozen public enum ForegroundColorAttribute: CodableAttributedStringKey {
        public typealias Value = NSColor
        public static let name = "NSColor"
        public static func encode(_ value: NSColor, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSColor { try _AKArquivo.decode(NSColor.self, from: decoder) }
    }
    @frozen public enum BackgroundColorAttribute: CodableAttributedStringKey {
        public typealias Value = NSColor
        public static let name = "NSBackgroundColor"
        public static func encode(_ value: NSColor, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSColor { try _AKArquivo.decode(NSColor.self, from: decoder) }
    }
    @frozen public enum LigatureAttribute: CodableAttributedStringKey {
        public typealias Value = Int
        public static let name = "NSLigature"
    }
    @frozen public enum KernAttribute: CodableAttributedStringKey {
        public typealias Value = CGFloat
        public static let name = "NSKern"
    }
    @frozen public enum TrackingAttribute: CodableAttributedStringKey {
        public typealias Value = CGFloat
        public static let name = "CTTracking"
    }
    /// No Objective-C o valor é um NSNumber com o rawValue (a conformidade ObjectiveCConvertibleAttributedStringKey fica
    /// de fora: o Foundation do mOS compila o swift-foundation sem FOUNDATION_FRAMEWORK, que é onde o protocolo mora).
    @frozen public enum StrikethroughStyleAttribute: CodableAttributedStringKey {
        public typealias Value = NSUnderlineStyle
        public typealias ObjectiveCValue = NSNumber
        public static let name = "NSStrikethrough"
        public static func encode(_ value: NSUnderlineStyle, to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(value.rawValue)
        }
        public static func decode(from decoder: any Decoder) throws -> NSUnderlineStyle {
            let c = try decoder.singleValueContainer()
            return NSUnderlineStyle(rawValue: try c.decode(Int.self))
        }
    }
    /// No Objective-C o valor é um NSNumber com o rawValue (a conformidade ObjectiveCConvertibleAttributedStringKey fica
    /// de fora: o Foundation do mOS compila o swift-foundation sem FOUNDATION_FRAMEWORK, que é onde o protocolo mora).
    @frozen public enum UnderlineStyleAttribute: CodableAttributedStringKey {
        public typealias Value = NSUnderlineStyle
        public typealias ObjectiveCValue = NSNumber
        public static let name = "NSUnderline"
        public static func encode(_ value: NSUnderlineStyle, to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(value.rawValue)
        }
        public static func decode(from decoder: any Decoder) throws -> NSUnderlineStyle {
            let c = try decoder.singleValueContainer()
            return NSUnderlineStyle(rawValue: try c.decode(Int.self))
        }
    }
    @frozen public enum StrokeColorAttribute: CodableAttributedStringKey {
        public typealias Value = NSColor
        public static let name = "NSStrokeColor"
        public static func encode(_ value: NSColor, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSColor { try _AKArquivo.decode(NSColor.self, from: decoder) }
    }
    @frozen public enum StrokeWidthAttribute: CodableAttributedStringKey {
        public typealias Value = CGFloat
        public static let name = "NSStrokeWidth"
    }
    @frozen public enum ShadowAttribute: CodableAttributedStringKey {
        public typealias Value = NSShadow
        public static let name = "NSShadow"
        public static func encode(_ value: NSShadow, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSShadow { try _AKArquivo.decode(NSShadow.self, from: decoder) }
    }
    /// O valor vai codificado como o texto do estilo (NSTextEffectLetterpressStyle = "_UIKitNewLetterpressStyle").
    @frozen public enum TextEffectAttribute: CodableAttributedStringKey {
        public typealias Value = NSTextEffectStyle
        public static let name = "NSTextEffect"
        public static func encode(_ value: NSTextEffectStyle, to encoder: any Encoder) throws {
            var c = encoder.singleValueContainer()
            try c.encode(value.rawValue as String)
        }
        public static func decode(from decoder: any Decoder) throws -> NSTextEffectStyle {
            let c = try decoder.singleValueContainer()
            return NSTextEffectStyle(rawValue: try c.decode(String.self) as NSString)
        }
    }
    @frozen public enum AttachmentAttribute: CodableAttributedStringKey {
        public typealias Value = NSTextAttachment
        public static let name = "NSAttachment"
        public static func encode(_ value: NSTextAttachment, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSTextAttachment { try _AKArquivo.decode(NSTextAttachment.self, from: decoder) }
    }
    @frozen public enum BaselineOffsetAttribute: CodableAttributedStringKey {
        public typealias Value = CGFloat
        public static let name = "NSBaselineOffset"
    }
    @frozen public enum UnderlineColorAttribute: CodableAttributedStringKey {
        public typealias Value = NSColor
        public static let name = "NSUnderlineColor"
        public static func encode(_ value: NSColor, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSColor { try _AKArquivo.decode(NSColor.self, from: decoder) }
    }
    @frozen public enum StrikethroughColorAttribute: CodableAttributedStringKey {
        public typealias Value = NSColor
        public static let name = "NSStrikethroughColor"
        public static func encode(_ value: NSColor, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSColor { try _AKArquivo.decode(NSColor.self, from: decoder) }
    }
    @frozen public enum ObliquenessAttribute: CodableAttributedStringKey {
        public typealias Value = CGFloat
        public static let name = "NSObliqueness"
    }
    @frozen public enum ExpansionAttribute: CodableAttributedStringKey {
        public typealias Value = CGFloat
        public static let name = "NSExpansion"
    }
    @frozen public enum ToolTipAttribute: CodableAttributedStringKey {
        public typealias Value = String
        public static let name = "NSToolTip"
    }
    @frozen public enum MarkedClauseSegmentAttribute: CodableAttributedStringKey {
        public typealias Value = Int
        public static let name = "NSMarkedClauseSegment"
    }
    @frozen public enum SuperscriptAttribute: CodableAttributedStringKey {
        public typealias Value = Int
        public static let name = "NSSuperScript"
    }
    @frozen public enum TextAlternativesAttribute: CodableAttributedStringKey {
        public typealias Value = NSTextAlternatives
        public static let name = "NSTextAlternatives"
        public static func encode(_ value: NSTextAlternatives, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSTextAlternatives { try _AKArquivo.decode(NSTextAlternatives.self, from: decoder) }
    }
    @frozen public enum GlyphInfoAttribute: CodableAttributedStringKey {
        public typealias Value = NSGlyphInfo
        public static let name = "NSGlyphInfo"
        public static func encode(_ value: NSGlyphInfo, to encoder: any Encoder) throws { try _AKArquivo.encode(value, to: encoder) }
        public static func decode(from decoder: any Decoder) throws -> NSGlyphInfo { try _AKArquivo.decode(NSGlyphInfo.self, from: decoder) }
    }
    @frozen public enum CursorAttribute: AttributedStringKey {
        public typealias Value = NSCursor
        public static let name = "NSCursor"
    }
}
