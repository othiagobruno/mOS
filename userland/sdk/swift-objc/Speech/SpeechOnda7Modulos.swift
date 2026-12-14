// mOS — Speech: a API Swift nova (macOS 26) dos módulos de análise de fala: SpeechModule, SpeechTranscriber,
// DictationTranscriber, SpeechDetector, os resultados e os atributos de AttributedString. Assinaturas do
// Speech.swiftinterface do SDK. O mOS não tem os modelos de reconhecimento de fala: SpeechTranscriber.isAvailable é
// false, nenhuma língua é suportada nem instalada, nenhum formato de áudio é compatível, e a análise termina os
// resultados de cada módulo com SFSpeechError.Code.noModel (o código que o macOS usa quando o modelo não existe).

@_exported import Speech
import Foundation
import CoreMedia

// MARK: - protocolos

public protocol SpeechModule: AnyObject, Sendable {
    var results: Self.Results { get }
    associatedtype Results: Sendable, AsyncSequence where Self.Results.Failure == any Error
    associatedtype Result: SpeechModuleResult, Sendable where Self.Result == Self.Results.Element
    var availableCompatibleAudioFormats: [AVAudioFormat] { get async }
}

public protocol SpeechModuleResult {
    var range: CMTimeRange { get }
    var resultsFinalizationTime: CMTime { get }
}

extension SpeechModuleResult {
    /// O resultado é final quando o analisador já finalizou todo o áudio que ele cobre.
    public var isFinal: Bool { !(resultsFinalizationTime < range.end) }
}

public protocol LocaleDependentSpeechModule: SpeechModule {
    static var supportedLocales: [Locale] { get async }
    static func supportedLocale(equivalentTo locale: Locale) async -> Locale?
    var selectedLocales: [Locale] { get }
}

/// O canal de resultados de um módulo: o analisador termina o fluxo (com ou sem erro) por aqui.
protocol ModuloComCanal: AnyObject {
    func encerrarResultados(_ erro: (any Error)?)
}

final class CanalDeResultados<R: Sendable>: @unchecked Sendable {
    let fluxo: AsyncThrowingStream<R, any Error>
    let continuacao: AsyncThrowingStream<R, any Error>.Continuation

    init() {
        (fluxo, continuacao) = AsyncThrowingStream<R, any Error>.makeStream()
    }

    func encerrar(_ erro: (any Error)?) {
        if let e = erro { continuacao.finish(throwing: e) } else { continuacao.finish() }
    }
}

/// Sem modelos de fala no sistema, nenhuma língua é suportada: a busca por equivalente não acha nenhuma.
func localeEquivalente(_ locale: Locale, em lista: [Locale]) -> Locale? {
    if let igual = lista.first(where: { $0.identifier == locale.identifier }) { return igual }
    return lista.first { $0.language.languageCode == locale.language.languageCode && locale.language.languageCode != nil }
}

func erroSemModelo() -> SFSpeechError { SFSpeechError(.noModel) }

// MARK: - SpeechTranscriber

public final class SpeechTranscriber: SpeechModule, LocaleDependentSpeechModule, ModuloComCanal {
    let locale: Locale
    let opcoes: Preset
    let canal = CanalDeResultados<Result>()

    init(locale: Locale, opcoes: Preset) {
        self.locale = locale
        self.opcoes = opcoes
    }

    public convenience init(locale: Locale, preset: SpeechTranscriber.Preset) {
        self.init(locale: locale, opcoes: preset)
    }

    public convenience init(locale: Locale, transcriptionOptions: Set<SpeechTranscriber.TranscriptionOption>,
                            reportingOptions: Set<SpeechTranscriber.ReportingOption>,
                            attributeOptions: Set<SpeechTranscriber.ResultAttributeOption>) {
        self.init(locale: locale, opcoes: Preset(transcriptionOptions: transcriptionOptions, reportingOptions: reportingOptions,
                                                 attributeOptions: attributeOptions))
    }

    public struct Preset: Sendable, Equatable, Hashable {
        public static let transcription = Preset(transcriptionOptions: [], reportingOptions: [], attributeOptions: [])
        public static let transcriptionWithAlternatives = Preset(transcriptionOptions: [],
                                                                 reportingOptions: [.alternativeTranscriptions], attributeOptions: [])
        public static let timeIndexedTranscriptionWithAlternatives = Preset(transcriptionOptions: [],
                                                                            reportingOptions: [.alternativeTranscriptions],
                                                                            attributeOptions: [.audioTimeRange])
        public static let progressiveTranscription = Preset(transcriptionOptions: [],
                                                            reportingOptions: [.volatileResults, .fastResults], attributeOptions: [])
        public static let timeIndexedProgressiveTranscription = Preset(transcriptionOptions: [],
                                                                       reportingOptions: [.volatileResults, .fastResults],
                                                                       attributeOptions: [.audioTimeRange])

        public init(transcriptionOptions: Set<SpeechTranscriber.TranscriptionOption>,
                    reportingOptions: Set<SpeechTranscriber.ReportingOption>,
                    attributeOptions: Set<SpeechTranscriber.ResultAttributeOption>) {
            self.transcriptionOptions = transcriptionOptions
            self.reportingOptions = reportingOptions
            self.attributeOptions = attributeOptions
        }

        public var transcriptionOptions: Set<SpeechTranscriber.TranscriptionOption>
        public var reportingOptions: Set<SpeechTranscriber.ReportingOption>
        public var attributeOptions: Set<SpeechTranscriber.ResultAttributeOption>
    }

    public enum TranscriptionOption: CaseIterable, Sendable, Equatable, Hashable {
        case etiquetteReplacements

        public static let allCases: [SpeechTranscriber.TranscriptionOption] = [.etiquetteReplacements]
    }

    public enum ReportingOption: CaseIterable, Sendable, Equatable, Hashable {
        case volatileResults
        case alternativeTranscriptions
        case fastResults
    }

    public enum ResultAttributeOption: CaseIterable, Sendable, Equatable, Hashable {
        case audioTimeRange
        case transcriptionConfidence
    }

    /// O transcritor precisa do modelo de fala do sistema, que o mOS não tem.
    public static var isAvailable: Bool { false }

    public static var supportedLocales: [Locale] {
        get async { [] }
    }

    public static func supportedLocale(equivalentTo locale: Locale) async -> Locale? {
        localeEquivalente(locale, em: await supportedLocales)
    }

    public static var installedLocales: [Locale] {
        get async { [] }
    }

    public final var selectedLocales: [Locale] { [locale] }

    public final var availableCompatibleAudioFormats: [AVAudioFormat] {
        get async { [] }
    }

    public final var results: some Sendable & AsyncSequence<SpeechTranscriber.Result, any Error> { canal.fluxo }

    func encerrarResultados(_ erro: (any Error)?) { canal.encerrar(erro) }

    public struct Result: SpeechModuleResult, Sendable, CustomStringConvertible, Equatable, Hashable {
        public let range: CMTimeRange
        public let resultsFinalizationTime: CMTime
        let texto: AttributedString
        public var text: AttributedString { texto }
        public let alternatives: [AttributedString]

        public var description: String { String(texto.characters) }
    }
}

// MARK: - DictationTranscriber

public final class DictationTranscriber: SpeechModule, LocaleDependentSpeechModule, ModuloComCanal {
    let locale: Locale
    let opcoes: Preset
    let canal = CanalDeResultados<Result>()

    init(locale: Locale, opcoes: Preset) {
        self.locale = locale
        self.opcoes = opcoes
    }

    public convenience init(locale: Locale, preset: DictationTranscriber.Preset) {
        self.init(locale: locale, opcoes: preset)
    }

    public convenience init(locale: Locale, contentHints: Set<DictationTranscriber.ContentHint>,
                            transcriptionOptions: Set<DictationTranscriber.TranscriptionOption>,
                            reportingOptions: Set<DictationTranscriber.ReportingOption>,
                            attributeOptions: Set<DictationTranscriber.ResultAttributeOption>) {
        self.init(locale: locale, opcoes: Preset(contentHints: contentHints, transcriptionOptions: transcriptionOptions,
                                                 reportingOptions: reportingOptions, attributeOptions: attributeOptions))
    }

    public struct Preset: Sendable, Equatable, Hashable {
        public static let phrase = Preset(contentHints: [.shortForm], transcriptionOptions: [], reportingOptions: [],
                                          attributeOptions: [])
        public static let shortDictation = Preset(contentHints: [.shortForm], transcriptionOptions: [.punctuation],
                                                  reportingOptions: [], attributeOptions: [])
        public static let progressiveShortDictation = Preset(contentHints: [.shortForm], transcriptionOptions: [.punctuation],
                                                             reportingOptions: [.volatileResults, .frequentFinalization],
                                                             attributeOptions: [])
        public static let longDictation = Preset(contentHints: [], transcriptionOptions: [.punctuation], reportingOptions: [],
                                                 attributeOptions: [])
        public static let progressiveLongDictation = Preset(contentHints: [], transcriptionOptions: [.punctuation],
                                                            reportingOptions: [.volatileResults], attributeOptions: [])
        public static let timeIndexedLongDictation = Preset(contentHints: [], transcriptionOptions: [.punctuation],
                                                            reportingOptions: [], attributeOptions: [.audioTimeRange])

        public init(contentHints: Set<DictationTranscriber.ContentHint>,
                    transcriptionOptions: Set<DictationTranscriber.TranscriptionOption>,
                    reportingOptions: Set<DictationTranscriber.ReportingOption>,
                    attributeOptions: Set<DictationTranscriber.ResultAttributeOption>) {
            self.contentHints = contentHints
            self.transcriptionOptions = transcriptionOptions
            self.reportingOptions = reportingOptions
            self.attributeOptions = attributeOptions
        }

        public var contentHints: Set<DictationTranscriber.ContentHint>
        public var transcriptionOptions: Set<DictationTranscriber.TranscriptionOption>
        public var reportingOptions: Set<DictationTranscriber.ReportingOption>
        public var attributeOptions: Set<DictationTranscriber.ResultAttributeOption>
    }

    public struct ContentHint: Sendable, Equatable, Hashable {
        let nome: String
        /// a configuração do modelo de linguagem próprio (só em customizedLanguage); objeto imutável
        nonisolated(unsafe) let configuracao: SFSpeechLanguageModel.Configuration?

        init(nome: String, configuracao: SFSpeechLanguageModel.Configuration? = nil) {
            self.nome = nome
            self.configuracao = configuracao
        }

        public static let shortForm = ContentHint(nome: "shortForm")
        public static let farField = ContentHint(nome: "farField")
        public static let atypicalSpeech = ContentHint(nome: "atypicalSpeech")

        public static func customizedLanguage(modelConfiguration: SFSpeechLanguageModel.Configuration) -> DictationTranscriber.ContentHint {
            ContentHint(nome: "customizedLanguage", configuracao: modelConfiguration)
        }
    }

    public enum TranscriptionOption: CaseIterable, Sendable, Equatable, Hashable {
        case punctuation
        case emoji
        case etiquetteReplacements
    }

    public enum ReportingOption: CaseIterable, Sendable, Equatable, Hashable {
        case volatileResults
        case alternativeTranscriptions
        case frequentFinalization
    }

    public enum ResultAttributeOption: CaseIterable, Sendable, Equatable, Hashable {
        case audioTimeRange
        case transcriptionConfidence
    }

    public static var supportedLocales: [Locale] {
        get async { [] }
    }

    public static func supportedLocale(equivalentTo locale: Locale) async -> Locale? {
        localeEquivalente(locale, em: await supportedLocales)
    }

    public static var installedLocales: [Locale] {
        get async { [] }
    }

    public final var selectedLocales: [Locale] { [locale] }

    public final var availableCompatibleAudioFormats: [AVAudioFormat] {
        get async { [] }
    }

    public final var results: some Sendable & AsyncSequence<DictationTranscriber.Result, any Error> { canal.fluxo }

    func encerrarResultados(_ erro: (any Error)?) { canal.encerrar(erro) }

    public struct Result: SpeechModuleResult, Sendable, CustomStringConvertible, Equatable, Hashable {
        public let range: CMTimeRange
        public let resultsFinalizationTime: CMTime
        let texto: AttributedString
        public var text: AttributedString { texto }
        public let alternatives: [AttributedString]

        public var description: String { String(texto.characters) }
    }
}

// MARK: - SpeechDetector

public final class SpeechDetector: SpeechModule, ModuloComCanal {
    let opcoes: DetectionOptions
    let reportaResultados: Bool
    let canal = CanalDeResultados<Result>()

    public init(detectionOptions: SpeechDetector.DetectionOptions, reportResults: Bool) {
        opcoes = detectionOptions
        reportaResultados = reportResults
    }

    public convenience init() {
        self.init(detectionOptions: DetectionOptions(sensitivityLevel: .medium), reportResults: false)
    }

    public enum SensitivityLevel: Int, CaseIterable, Sendable, Equatable, Hashable {
        case low
        case medium
        case high
    }

    public struct DetectionOptions: Sendable, Equatable, Hashable {
        public let sensitivityLevel: SpeechDetector.SensitivityLevel

        public init(sensitivityLevel: SpeechDetector.SensitivityLevel) {
            self.sensitivityLevel = sensitivityLevel
        }
    }

    public final var results: some Sendable & AsyncSequence<SpeechDetector.Result, any Error> { canal.fluxo }

    func encerrarResultados(_ erro: (any Error)?) { canal.encerrar(erro) }

    public struct Result: SpeechModuleResult, Sendable, CustomStringConvertible {
        public let range: CMTimeRange
        public let resultsFinalizationTime: CMTime
        public let speechDetected: Bool

        public var description: String {
            "SpeechDetector.Result(\(range.start.seconds)s–\(range.end.seconds)s, fala: \(speechDetected))"
        }
    }

    /// O detector também roda sobre o modelo de fala do sistema: nenhum formato é compatível sem ele.
    public final var availableCompatibleAudioFormats: [AVAudioFormat] { [] }
}

// MARK: - atributos de AttributedString

extension AttributeScopes {
    public struct SpeechAttributes: AttributeScope {
        public let transcriptionConfidence: AttributeScopes.SpeechAttributes.ConfidenceAttribute
        public let audioTimeRange: AttributeScopes.SpeechAttributes.TimeRangeAttribute

        public struct ConfidenceAttribute: CodableAttributedStringKey {
            public static let name = "SFTranscriptionConfidence"
            public typealias Value = Double
        }

        public struct TimeRangeAttribute: CodableAttributedStringKey {
            public static let name = "SFAudioTimeRange"
            public typealias Value = CMTimeRange

            enum Chave: String, CodingKey { case startValue, startTimescale, durationValue, durationTimescale }

            public static func encode(_ value: AttributeScopes.SpeechAttributes.TimeRangeAttribute.Value, to encoder: any Encoder) throws {
                var c = encoder.container(keyedBy: Chave.self)
                try c.encode(value.start.value, forKey: .startValue)
                try c.encode(value.start.timescale, forKey: .startTimescale)
                try c.encode(value.duration.value, forKey: .durationValue)
                try c.encode(value.duration.timescale, forKey: .durationTimescale)
            }

            public static func decode(from decoder: any Decoder) throws -> AttributeScopes.SpeechAttributes.TimeRangeAttribute.Value {
                let c = try decoder.container(keyedBy: Chave.self)
                let inicio = CMTime(value: try c.decode(CMTimeValue.self, forKey: .startValue),
                                    timescale: try c.decode(CMTimeScale.self, forKey: .startTimescale))
                let duracao = CMTime(value: try c.decode(CMTimeValue.self, forKey: .durationValue),
                                     timescale: try c.decode(CMTimeScale.self, forKey: .durationTimescale))
                return CMTimeRange(start: inicio, duration: duracao)
            }
        }

        public typealias DecodingConfiguration = AttributeScopeCodableConfiguration
        public typealias EncodingConfiguration = AttributeScopeCodableConfiguration
    }
}

extension AttributeDynamicLookup {
    public subscript<T>(dynamicMember keyPath: KeyPath<AttributeScopes.SpeechAttributes, T>) -> T where T: AttributedStringKey {
        self[T.self]
    }
}

extension AttributedString {
    /// A faixa de texto cujos atributos audioTimeRange cruzam o intervalo de tempo dado.
    public func rangeOfAudioTimeRangeAttributes(intersecting timeRange: CMTimeRange) -> Range<AttributedString.Index>? {
        var inicio: AttributedString.Index?
        var fim: AttributedString.Index?
        for (faixaTempo, faixa) in runs[AttributeScopes.SpeechAttributes.TimeRangeAttribute.self] {
            guard let t = faixaTempo else { continue }
            guard t.start < timeRange.end && timeRange.start < t.end else { continue }
            if inicio == nil || faixa.lowerBound < inicio! { inicio = faixa.lowerBound }
            if fim == nil || faixa.upperBound > fim! { fim = faixa.upperBound }
        }
        guard let i = inicio, let f = fim else { return nil }
        return i..<f
    }
}

// MARK: - códigos de erro da API nova (valores do Speech.framework do macOS)

extension SFSpeechError.Code {
    public static var audioDisordered: SFSpeechError.Code { SFSpeechError.Code(rawValue: 17)! }
    public static var unexpectedAudioFormat: SFSpeechError.Code { SFSpeechError.Code(rawValue: 3)! }
    public static var noModel: SFSpeechError.Code { SFSpeechError.Code(rawValue: 4)! }
    public static var assetLocaleNotAllocated: SFSpeechError.Code { SFSpeechError.Code(rawValue: 10)! }
    public static var tooManyAssetLocalesAllocated: SFSpeechError.Code { SFSpeechError.Code(rawValue: 11)! }
    public static var incompatibleAudioFormats: SFSpeechError.Code { SFSpeechError.Code(rawValue: 5)! }
    public static var moduleOutputFailed: SFSpeechError.Code { SFSpeechError.Code(rawValue: 9)! }
    public static var cannotAllocateUnsupportedLocale: SFSpeechError.Code { SFSpeechError.Code(rawValue: 15)! }
    public static var insufficientResources: SFSpeechError.Code { SFSpeechError.Code(rawValue: 16)! }
    public static var cannotConfigureAudioSystem: SFSpeechError.Code { SFSpeechError.Code(rawValue: 18)! }
}
