// mOS — overlay Swift do DataDetection (onda 13): a API pública do .swiftinterface do SDK (DataDetector, MatchType,
// Options, Match, HighlightStyle e SemanticDetails com os dez tipos de dado), com a detecção feita de verdade em
// DataDetectionOnda13Analise.swift. O módulo é só Swift: o framework da Apple não publica API C/ObjC que um app use
// (DDMatch.h é a camada antiga do DataDetectorsCore, sem classe pública com corpo no SDK), então não há include/.
//
// Comportamento conferido contra o DataDetection do macOS 27 (programa de teste no host, fora do build):
//  * link, e-mail e telefone saem com o destaque .url; os outros tipos, com .regular; uma data só relativa sem hora
//    ("amanhã", "sexta-feira") sai com .hidden;
//  * um evento de dia inteiro começa ao meio-dia do fuso do documento; startTimeZone/endTimeZone ficam nil;
//  * o Codable do Match grava "originalRange" ([posição, comprimento] em UTF-16), "preferredHighlightStyle" e
//    "details"; o Match decodificado volta com range nil (o String.Index não sobrevive fora da string) e a igualdade
//    e o hash não olham o range, só a posição original, o destaque e os detalhes, como no macOS. O macOS grava
//    também "originalResultData" (o DDScannerResult arquivado com NSKeyedArchiver, interno do DataDetectorsCore):
//    aqui não é gravado e é ignorado na leitura;
//  * o Measurement grava as dimensões possíveis como "tipo.símbolo" (ex.: "length.km") na chave
//    "possibleDimensions"; o macOS grava um NSKeyedArchiver de NSDimension em "possibleDimensionsData".

import Foundation

public enum DataDetector {
    public struct MatchType: OptionSet, Sendable {
        public let rawValue: UInt64
        public init(rawValue: UInt64) { self.rawValue = rawValue }
        // os mesmos bits do DataDetection do macOS (lidos do framework)
        public static let link = MatchType(rawValue: 1 << 1)
        public static let emailAddress = MatchType(rawValue: 1 << 9)
        public static let phoneNumber = MatchType(rawValue: 1 << 0)
        public static let postalAddress = MatchType(rawValue: 1 << 2)
        public static let calendarEvent = MatchType(rawValue: 1 << 3)
        public static let moneyAmount = MatchType(rawValue: 1 << 7)
        public static let measurement = MatchType(rawValue: 1 << 8)
        public static let flightNumber = MatchType(rawValue: 1 << 5)
        public static let shipmentTrackingNumber = MatchType(rawValue: 1 << 4)
        public static let paymentIdentifier = MatchType(rawValue: 1 << 11)
        public static let all: MatchType = [.link, .emailAddress, .phoneNumber, .postalAddress, .calendarEvent,
                                            .moneyAmount, .measurement, .flightNumber, .shipmentTrackingNumber,
                                            .paymentIdentifier]
        public typealias ArrayLiteralElement = MatchType
        public typealias Element = MatchType
        public typealias RawValue = UInt64
    }

    public struct Options: Sendable {
        public init() {}
        /// A data de referência das datas relativas ("amanhã", "sexta que vem"); nil = agora.
        public var documentDate: Date?
        /// O fuso das datas e horas sem fuso no texto; nil = o fuso atual.
        public var documentTimeZone: TimeZone?
        /// O idioma do texto (desempata d/m e m/d, por exemplo); nil = o do sistema.
        public var documentLanguageCode: Locale.LanguageCode?
        /// A região do texto (ordem de dia e mês, moeda do "$", identificadores de pagamento); nil = a do sistema.
        public var documentRegion: Locale.Region?
    }

    public struct Match: Sendable {
        public enum HighlightStyle: Sendable {
            case hidden
            case url
            case regular
        }

        public enum SemanticDetails: Sendable {
            public struct Link: Sendable {
                public let url: URL
            }
            case link(Link)

            public struct EmailAddress: Sendable {
                public let emailAddress: String
                public let label: String?
            }
            case emailAddress(EmailAddress)

            public struct PhoneNumber: Sendable {
                public let phoneNumber: String
                public let label: String?
            }
            case phoneNumber(PhoneNumber)

            public struct PostalAddress: Sendable {
                public let fullAddress: String
                public let street: String?
                public let city: String?
                public let state: String?
                public let postalCode: String?
                public let region: String?
                public let regionCode: Locale.Region?
                public let label: String?
            }
            case postalAddress(PostalAddress)

            public struct CalendarEvent: Sendable {
                public let allDay: Bool
                public let startDate: Date?
                public let startTimeZone: TimeZone?
                public let endDate: Date?
                public let endTimeZone: TimeZone?
            }
            case calendarEvent(CalendarEvent)

            public struct MoneyAmount: Sendable {
                public let currency: Locale.Currency
                public let amount: Decimal
            }
            case moneyAmount(MoneyAmount)

            public struct FlightNumber: Sendable {
                public let airlineCode: String
                public let flightNumber: Int
            }
            case flightNumber(FlightNumber)

            public struct ShipmentTrackingNumber: Sendable {
                public let carrier: String
                public let trackingNumber: String
                public let trackingURL: URL?
            }
            case shipmentTrackingNumber(ShipmentTrackingNumber)

            public struct Measurement: @unchecked Sendable {
                public let value: Double
                public let possibleDimensions: [Dimension]

                /// O valor na unidade pedida: a dimensão possível do mesmo tipo da unidade (UnitLength, UnitMass...)
                /// convertida para ela; sem dimensão desse tipo, o valor fica como está, na unidade pedida.
                public func measurement<D>(in dimension: D) -> Foundation.Measurement<D> where D: Dimension {
                    for d in possibleDimensions where type(of: d) == type(of: dimension) || d.isKind(of: type(of: dimension)) {
                        if let u = d as? D {
                            return Foundation.Measurement(value: value, unit: u).converted(to: dimension)
                        }
                    }
                    return Foundation.Measurement(value: value, unit: dimension)
                }
            }
            case measurement(Measurement)

            public struct PaymentIdentifier: Sendable {
                public enum PaymentSystem: Sendable {
                    case unifiedPaymentsInterface
                }
                public let identifier: String
                public let type: PaymentSystem
            }
            case paymentIdentifier(PaymentIdentifier)
        }

        public let range: Range<String.Index>?
        public let preferredHighlightStyle: HighlightStyle
        public let details: SemanticDetails
        // a posição do achado na string original, em UTF-16 (o "originalRange" do Codable)
        let originalLocation: Int
        let originalLength: Int

        init(range: Range<String.Index>?, preferredHighlightStyle: HighlightStyle, details: SemanticDetails,
             originalLocation: Int, originalLength: Int) {
            self.range = range
            self.preferredHighlightStyle = preferredHighlightStyle
            self.details = details
            self.originalLocation = originalLocation
            self.originalLength = originalLength
        }
    }
}

// ---------------------------------------------------------------- dataDetectorMatches

extension StringProtocol {
    /// Os dados reconhecidos no texto, na ordem em que aparecem, como uma sequência assíncrona que não falha.
    public func dataDetectorMatches(_ types: DataDetector.MatchType = .all,
                                    options: DataDetector.Options = DataDetector.Options())
        -> some AsyncSequence<DataDetector.Match, Never> {
        _DDSequenciaDeAchados(achados: _DDAnalisador(texto: self, opcoes: options).analisar(types))
    }
}

struct _DDSequenciaDeAchados: AsyncSequence, Sendable {
    typealias Element = DataDetector.Match
    typealias Failure = Never
    let achados: [DataDetector.Match]

    struct AsyncIterator: AsyncIteratorProtocol {
        typealias Element = DataDetector.Match
        typealias Failure = Never
        var resto: IndexingIterator<[DataDetector.Match]>
        mutating func next() async -> DataDetector.Match? { resto.next() }
        mutating func next(isolation actor: isolated (any Actor)?) async throws(Never) -> DataDetector.Match? { resto.next() }
    }

    func makeAsyncIterator() -> AsyncIterator { AsyncIterator(resto: achados.makeIterator()) }
}

// ---------------------------------------------------------------- Codable, Hashable

extension DataDetector.Match.HighlightStyle: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.CalendarEvent: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.EmailAddress: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.FlightNumber: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.Link: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.MoneyAmount: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.PaymentIdentifier.PaymentSystem: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.PaymentIdentifier: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.PhoneNumber: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.PostalAddress: Codable, Hashable {}
extension DataDetector.Match.SemanticDetails.ShipmentTrackingNumber: Codable, Hashable {}
extension DataDetector.MatchType: Codable, Hashable {}
extension DataDetector.Options: Codable, Hashable {}

extension DataDetector.Match.SemanticDetails.Measurement: Codable, Hashable {
    private enum CodingKeys: String, CodingKey { case value, possibleDimensions }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        value = try c.decode(Double.self, forKey: .value)
        let nomes = try c.decodeIfPresent([String].self, forKey: .possibleDimensions) ?? []
        possibleDimensions = nomes.compactMap { _DDUnidades.dimensao(nomeada: $0) }
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(value, forKey: .value)
        try c.encode(possibleDimensions.compactMap { _DDUnidades.nome(de: $0) }, forKey: .possibleDimensions)
    }

    public static func == (a: Self, b: Self) -> Bool {
        a.value == b.value && a.possibleDimensions.count == b.possibleDimensions.count
            && zip(a.possibleDimensions, b.possibleDimensions).allSatisfy { $0.isEqual($1) }
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(value)
        for d in possibleDimensions { hasher.combine(d.symbol) }
    }
}

extension DataDetector.Match: Codable, Hashable {
    private enum CodingKeys: String, CodingKey { case originalRange, preferredHighlightStyle, details }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(originalLocation)
        hasher.combine(originalLength)
        hasher.combine(preferredHighlightStyle)
        hasher.combine(details)
    }

    public static func == (lhs: Self, rhs: Self) -> Bool {
        lhs.originalLocation == rhs.originalLocation && lhs.originalLength == rhs.originalLength
            && lhs.preferredHighlightStyle == rhs.preferredHighlightStyle && lhs.details == rhs.details
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        let r = try c.decodeIfPresent([Int].self, forKey: .originalRange) ?? []
        originalLocation = r.count > 0 ? r[0] : 0
        originalLength = r.count > 1 ? r[1] : 0
        preferredHighlightStyle = try c.decode(HighlightStyle.self, forKey: .preferredHighlightStyle)
        details = try c.decode(SemanticDetails.self, forKey: .details)
        range = nil
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode([originalLocation, originalLength], forKey: .originalRange)
        try c.encode(preferredHighlightStyle, forKey: .preferredHighlightStyle)
        try c.encode(details, forKey: .details)
    }
}
