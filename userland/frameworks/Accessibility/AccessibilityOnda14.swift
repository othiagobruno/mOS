// mOS — Accessibility (Swift), onda 14: o que faltava do escopo AttributeScopes.AccessibilityAttributes e dos avisos.
//  - as chaves de texto do macOS 12/27 que o escopo não tinha: contexto textual (TextualContextAttribute), anúncio na
//    fila (QueueAnnouncementAttribute, obsoleta) e SSML da fala (SpeechSSMLAttribute);
//  - o Markdown (^[texto](accessibilityHeadingLevel: 2)) e o Codable de todas as chaves (markdownName no corpo de cada
//    tipo, em Accessibility.swift; decodeMarkdown das que pedem leitura própria);
//  - a conversão para o valor ObjC (objectiveCValue(for:)/value(for:)), com as regras do macOS medidas num Mac
//    (macOS 27.2): o tom ajustado é -1...1 no Swift e 0...2 no ObjC; valor desconhecido cai no padrão, sem erro. O
//    Foundation do mOS não tem o protocolo ObjectiveCConvertibleAttributedStringKey: as funções existem, a
//    conformidade não;
//  - AXPrefersHorizontalTextLayout() e AXAnimatedImagesEnabled() (funções C do libSystem, accessibility_onda14.c).

import Foundation

// MARK: - Avisos

// O _Info do macOS é NSAttributedString no Announcement e no PageScrolled; o Foundation do mOS não tem essa classe no
// Swift, e o padrão do protocolo (Any?) fica no lugar dela. LayoutChanged e ScreenChanged usam Any?, como no macOS.
extension AccessibilityNotification.LayoutChanged {
    public typealias _Info = Any?
}
extension AccessibilityNotification.ScreenChanged {
    public typealias _Info = Any?
}

// MARK: - Ajustes

/// Se o ajuste do sistema prefere texto horizontal nas línguas que também se escrevem na vertical.
@available(macOS, introduced: 14.0, deprecated: 15.0)
public func AXPrefersHorizontalTextLayout() -> Bool {
    __AXPrefersHorizontalTextLayout()
}

/// Se o ajuste do sistema deixa as imagens animadas se moverem.
@available(macOS, introduced: 14.0, deprecated: 15.0)
public func AXAnimatedImagesEnabled() -> Bool {
    __AXAnimatedImagesEnabled()
}

// MARK: - Chaves novas do escopo

extension AttributeScopes.AccessibilityAttributes {
    /// O contexto do texto (código-fonte, planilha, console...), que muda como o leitor de tela fala o trecho.
    @frozen public enum TextualContextAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = TextualContext
        public typealias ObjectiveCValue = NSString
        public static var name: String { "AXTextualContext" }
        public static let markdownName = "accessibilityTextualContext"

        public enum TextualContext: String, Codable, Sendable {
            case plain
            case console
            case fileSystem
            case messaging
            case narrative
            case sourceCode
            case spreadsheet
            case wordProcessing
        }

        /// No Markdown o valor é o nome do caso entre aspas; um nome desconhecido vira .plain (como no macOS).
        public static func decodeMarkdown(from decoder: any Decoder) throws -> TextualContext {
            let s = try decoder.singleValueContainer().decode(String.self)
            return TextualContext(rawValue: s) ?? .plain
        }

        /// O valor ObjC é a constante AXTextualContext... do Accessibility.
        public static func objectiveCValue(for value: TextualContext) throws -> NSString {
            switch value {
            case .plain: return NSString(string: "AXTextualContextPlain")
            case .console: return NSString(string: "AXTextualContextConsole")
            case .fileSystem: return NSString(string: "AXTextualContextFileSystem")
            case .messaging: return NSString(string: "AXTextualContextMessaging")
            case .narrative: return NSString(string: "AXTextualContextNarrative")
            case .sourceCode: return NSString(string: "AXTextualContextSourceCode")
            case .spreadsheet: return NSString(string: "AXTextualContextSpreadsheet")
            case .wordProcessing: return NSString(string: "AXTextualContextWordProcessing")
            }
        }

        /// A volta lê o nome do caso (é o que o macOS faz); o resto vira .plain.
        public static func value(for object: NSString) throws -> TextualContext {
            TextualContext(rawValue: String(describing: object)) ?? .plain
        }
    }

    /// Se o anúncio entra na fila em vez de interromper a fala (substituída pela prioridade do anúncio).
    @available(*, deprecated, renamed: "AnnouncementPriorityAttribute")
    @frozen public enum QueueAnnouncementAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = Bool
        public static var name: String { "AXQueueAnnouncement" }
        public static let markdownName = "accessibilitySpeechAnnouncementsQueued"
    }

    /// A fala do trecho descrita em SSML (<speak>...</speak>).
    @frozen public enum SpeechSSMLAttribute: CodableAttributedStringKey, MarkdownDecodableAttributedStringKey {
        public typealias Value = String
        public static var name: String { "AXSpeechAttributeSSML" }
        public static let markdownName = "accessibilitySpeechSSML"
    }
}

// MARK: - Codable, Markdown e valor ObjC das chaves que já existiam

extension AttributeScopes.AccessibilityAttributes.HeadingLevelAttribute: CodableAttributedStringKey,
    MarkdownDecodableAttributedStringKey {
    public typealias ObjectiveCValue = NSNumber

    /// No Markdown o nível é um número (1 a 6); fora disso vira .unspecified (como no macOS).
    public static func decodeMarkdown(from decoder: any Decoder) throws -> HeadingLevel {
        let n = try decoder.singleValueContainer().decode(Int.self)
        return HeadingLevel(rawValue: n) ?? .unspecified
    }
    public static func objectiveCValue(for value: HeadingLevel) throws -> NSNumber {
        NSNumber(value: value.rawValue)
    }
    public static func value(for object: NSNumber) throws -> HeadingLevel {
        HeadingLevel(rawValue: object.intValue) ?? .unspecified
    }
}

extension AttributeScopes.AccessibilityAttributes.IncludesPunctuationAttribute: CodableAttributedStringKey,
    MarkdownDecodableAttributedStringKey {}

extension AttributeScopes.AccessibilityAttributes.SpellOutAttribute: CodableAttributedStringKey,
    MarkdownDecodableAttributedStringKey {}

extension AttributeScopes.AccessibilityAttributes.AdjustedPitchAttribute: CodableAttributedStringKey,
    MarkdownDecodableAttributedStringKey {
    public typealias ObjectiveCValue = NSNumber

    /// O tom no Swift vai de -1 a 1 (0 = normal); o atributo ObjC guarda 0 a 2 (1 = normal).
    public static func objectiveCValue(for value: Double) throws -> NSNumber {
        NSNumber(value: value + 1)
    }
    public static func value(for object: NSNumber) throws -> Double {
        object.doubleValue - 1
    }
}

extension AttributeScopes.AccessibilityAttributes.IPANotationAttribute: CodableAttributedStringKey,
    MarkdownDecodableAttributedStringKey {}

extension AttributeScopes.AccessibilityAttributes.AnnouncementPriorityAttribute: CodableAttributedStringKey,
    MarkdownDecodableAttributedStringKey {
    public typealias ObjectiveCValue = NSString

    /// O valor ObjC é a constante AXAnnouncementPriority... do Accessibility.
    public static func objectiveCValue(for value: AnnouncementPriority) throws -> NSString {
        switch value {
        case .low: return NSString(string: "AXAnnouncementPriorityLow")
        case .default: return NSString(string: "AXAnnouncementPriorityDefault")
        case .high: return NSString(string: "AXAnnouncementPriorityHigh")
        }
    }
    /// A volta lê a constante; o resto vira .default.
    public static func value(for object: NSString) throws -> AnnouncementPriority {
        switch String(describing: object) {
        case "AXAnnouncementPriorityLow": return .low
        case "AXAnnouncementPriorityHigh": return .high
        default: return .default
        }
    }
}

extension AttributeScopes.AccessibilityAttributes.TextCustomAttribute: CodableAttributedStringKey,
    MarkdownDecodableAttributedStringKey {}
