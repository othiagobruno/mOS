// mOS — Accessibility (Swift): os avisos de acessibilidade tipados do macOS 14
// (AccessibilityNotification.Announcement("...").post(), LayoutChanged, ScreenChanged, PageScrolled).
// O aviso vai aos observadores AX pelo AppKit do libSystem (cx_ax_announce e cx_ax_post_named, em cgdisplay.c).
// Também: o escopo AttributeScopes.AccessibilityAttributes (nível de título, pontuação falada, prioridade do anúncio)
// e os inits Swift dos descritores de gráfico (AXChartDescriptor e afins, classes do libSystem em ax_chart.c).

import Foundation

/// Um aviso de acessibilidade que o app pode mandar com post().
public protocol _AccessibilityNotifications {
    /// O tipo da informação que acompanha o aviso (o padrão serve aos tipos que não dizem; ver AccessibilityOnda14.swift).
    associatedtype _Info = Any?
    func post()
    func _mosPost()
}

extension _AccessibilityNotifications {
    /// Manda o aviso aos observadores de acessibilidade (leitores de tela e automação).
    public func post() { _mosPost() }
}

public enum AccessibilityNotification {
    /// Pede que um texto seja anunciado.
    public struct Announcement: _AccessibilityNotifications {
        internal var _text: String
        public init(_ announcement: String) { _text = announcement }
        /// O texto atribuído; o anúncio fala o texto (os atributos de fala não mudam a voz do mOS).
        public init(_ announcement: AttributedString) { _text = String(announcement.characters) }
        public func _mosPost() { _text.withCString { cx_ax_announce($0, 90) } }
    }
    /// A disposição da tela mudou (um elemento apareceu, sumiu ou se moveu).
    public struct LayoutChanged: _AccessibilityNotifications {
        public init(_ element: Any? = nil) { _ = element }
        public func _mosPost() { cx_ax_post_named("AXLayoutChanged") }
    }
    /// A tela mudou por inteiro.
    public struct ScreenChanged: _AccessibilityNotifications {
        public init(_ element: Any? = nil) { _ = element }
        public func _mosPost() { cx_ax_post_named("AXScreenChanged") }
    }
    /// O conteúdo rolou; o texto descreve a nova posição.
    public struct PageScrolled: _AccessibilityNotifications {
        internal var _text: String
        public init(_ text: String) { _text = text }
        public init(_ announcement: AttributedString) { _text = String(announcement.characters) }
        public func _mosPost() { _text.withCString { cx_ax_announce($0, 50) }; cx_ax_post_named("AXPageScrolled") }
    }
}

// MARK: - AttributedString: escopo de acessibilidade

// Os nomes dos atributos (name) são os do mOS, não conferidos com um Mac: o AppKit do libSystem não lê esses
// atributos ao montar a árvore AX (o texto vai aos clientes sem nível de título nem marcas de fala).
extension AttributeScopes {
    public var accessibility: AccessibilityAttributes.Type { AccessibilityAttributes.self }

    public struct AccessibilityAttributes: AttributeScope {
        public let accessibilityHeadingLevel: HeadingLevelAttribute
        public let accessibilitySpeechIncludesPunctuation: IncludesPunctuationAttribute
        public let accessibilitySpeechSpellsOutCharacters: SpellOutAttribute
        public let accessibilitySpeechAdjustedPitch: AdjustedPitchAttribute
        public let accessibilitySpeechPhoneticNotation: IPANotationAttribute
        public let accessibilitySpeechAnnouncementPriority: AnnouncementPriorityAttribute
        public let accessibilityTextCustom: TextCustomAttribute
        // onda 14: as chaves do macOS 12/27 que faltavam (tipos em AccessibilityOnda14.swift)
        public let accessibilityTextualContext: TextualContextAttribute
        @available(*, deprecated, renamed: "accessibilitySpeechAnnouncementPriority")
        public let accessibilitySpeechAnnouncementsQueued: QueueAnnouncementAttribute
        public let accessibilitySpeechSSML: SpeechSSMLAttribute
    }
}

extension AttributeDynamicLookup {
    public subscript<T: AttributedStringKey>(dynamicMember keyPath: KeyPath<AttributeScopes.AccessibilityAttributes, T>) -> T {
        self[T.self]
    }
}

extension AttributeScopes.AccessibilityAttributes {
    /// O nível de título do trecho (h1 a h6) para a navegação por títulos do leitor de tela.
    @frozen public enum HeadingLevelAttribute: AttributedStringKey {
        public enum HeadingLevel: Int, Codable, Sendable {
            case unspecified, h1, h2, h3, h4, h5, h6
        }
        public typealias Value = HeadingLevel
        public static var name: String { "AXHeadingLevel" }
        /// O nome do atributo no Markdown (^[texto](accessibilityHeadingLevel: ...)), o do macOS.
        public static let markdownName = "accessibilityHeadingLevel"
    }
    /// A fala lê a pontuação do trecho.
    @frozen public enum IncludesPunctuationAttribute: AttributedStringKey {
        public typealias Value = Bool
        public static var name: String { "AXSpeechIncludesPunctuation" }
        /// O nome do atributo no Markdown (^[texto](accessibilitySpeechIncludesPunctuation: ...)), o do macOS.
        public static let markdownName = "accessibilitySpeechIncludesPunctuation"
    }
    /// A fala soletra o trecho.
    @frozen public enum SpellOutAttribute: AttributedStringKey {
        public typealias Value = Bool
        public static var name: String { "AXSpeechSpellOut" }
        /// O nome do atributo no Markdown (^[texto](accessibilitySpeechSpellsOutCharacters: ...)), o do macOS.
        public static let markdownName = "accessibilitySpeechSpellsOutCharacters"
    }
    /// Altura da voz do trecho (0 a 2, 1 = normal).
    @frozen public enum AdjustedPitchAttribute: AttributedStringKey {
        public typealias Value = Double
        public static var name: String { "AXSpeechPitch" }
        /// O nome do atributo no Markdown (^[texto](accessibilitySpeechAdjustedPitch: ...)), o do macOS.
        public static let markdownName = "accessibilitySpeechAdjustedPitch"
    }
    /// A pronúncia do trecho em IPA.
    @frozen public enum IPANotationAttribute: AttributedStringKey {
        public typealias Value = String
        public static var name: String { "AXSpeechIPANotation" }
        /// O nome do atributo no Markdown (^[texto](accessibilitySpeechPhoneticNotation: ...)), o do macOS.
        public static let markdownName = "accessibilitySpeechPhoneticNotation"
    }
    /// A prioridade de um anúncio (AccessibilityNotification.Announcement com texto atribuído).
    @frozen public enum AnnouncementPriorityAttribute: AttributedStringKey {
        public enum AnnouncementPriority: String, Codable, Sendable {
            case low
            case `default`
            case high
        }
        public typealias Value = AnnouncementPriority
        public static var name: String { "AXSpeechAnnouncementPriority" }
        /// O nome do atributo no Markdown (^[texto](accessibilitySpeechAnnouncementPriority: ...)), o do macOS.
        public static let markdownName = "accessibilitySpeechAnnouncementPriority"
    }
    /// Rótulos próprios do app para o trecho.
    @frozen public enum TextCustomAttribute: AttributedStringKey {
        public typealias Value = [String]
        public static var name: String { "AXTextCustom" }
        /// O nome do atributo no Markdown (^[texto](accessibilityTextCustom: ...)), o do macOS.
        public static let markdownName = "accessibilityTextCustom"
    }
}

// MARK: - Descritores de gráfico (Audio Graphs)

extension AXDataPoint {
    /// Um valor de um ponto: número ou categoria.
    public enum Value {
        case number(Double)
        case category(String)
        internal var _objc: AXDataPointValue {
            switch self {
            case .number(let n): return AXDataPointValue(__number: n)
            case .category(let c): return AXDataPointValue(__category: c as NSString)
            }
        }
    }

    public convenience init(x: Double, y: Double? = nil, additionalValues: [Value] = [], label: String? = nil) {
        self.init(__x: AXDataPointValue(__number: x), y: y.map { AXDataPointValue(__number: $0) },
                  additionalValues: additionalValues.map { $0._objc } as NSArray, label: label.map { $0 as NSString })
    }

    public convenience init(x: String, y: Double? = nil, additionalValues: [Value] = [], label: String? = nil) {
        self.init(__x: AXDataPointValue(__category: x as NSString), y: y.map { AXDataPointValue(__number: $0) },
                  additionalValues: additionalValues.map { $0._objc } as NSArray, label: label.map { $0 as NSString })
    }
}

extension AXNumericDataAxisDescriptor {
    public var range: ClosedRange<Double> {
        get { lowerBound...max(lowerBound, upperBound) }
        set { lowerBound = newValue.lowerBound; upperBound = newValue.upperBound }
    }
    public var gridlinePositions: [Double] {
        get { __gridlinePositions.map { ($0 as? NSNumber)?.doubleValue ?? 0 } }
        set { __gridlinePositions = newValue.map { NSNumber(value: $0) } as NSArray }
    }

    public convenience init(title: String, range: ClosedRange<Double>, gridlinePositions: [Double],
                            valueDescriptionProvider: @escaping (Double) -> String) {
        self.init(__title: title as NSString, lowerBound: range.lowerBound, upperBound: range.upperBound,
                  gridlinePositions: gridlinePositions.map { NSNumber(value: $0) } as NSArray,
                  valueDescriptionProvider: { valueDescriptionProvider($0) as NSString })
    }

}

extension AXChartDescriptor {
    public convenience init(title: String? = nil, summary: String? = nil, xAxis: any AXDataAxisDescriptor,
                            yAxis: AXNumericDataAxisDescriptor? = nil, additionalAxes: [any AXDataAxisDescriptor] = [],
                            series: [AXDataSeriesDescriptor]) {
        self.init(__title: title.map { $0 as NSString }, summary: summary.map { $0 as NSString }, xAxisDescriptor: xAxis,
                  yAxisDescriptor: yAxis, additionalAxes: additionalAxes.map { $0 as AnyObject } as NSArray,
                  series: series as NSArray)
    }

}
