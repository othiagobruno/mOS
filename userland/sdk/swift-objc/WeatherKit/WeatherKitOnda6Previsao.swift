// mOS — overlay Swift do WeatherKit: as previsões (minuto, hora, dia, partes do dia, tempo atual, alertas, Weather),
// a coleção Forecast, as comparações históricas, as tendências, os percentis e as estatísticas e resumos diários,
// horários e mensais. Assinaturas do WeatherKit.swiftinterface do SDK; código do mOS.
// Como no macOS, nenhum destes tipos tem init público: o app os recebe do WeatherService ou os decodifica (Codable).
// O mOS não tem o serviço de clima (WeatherKitOnda6Servico.swift), então na prática eles só chegam por decodificação.
import Foundation

// MARK: - MinuteWeather

/// A previsão de um minuto da próxima hora.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct MinuteWeather {
    public var date: Date
    public var precipitation: Precipitation
    public var precipitationChance: Double
    public var precipitationIntensity: Measurement<UnitSpeed>
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MinuteWeather: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MinuteWeather: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MinuteWeather: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MinuteWeather: Sendable {}

// MARK: - HourWeather

/// A previsão de uma hora.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct HourWeather {
    public var date: Date
    public var cloudCover: Double
    public var cloudCoverByAltitude: CloudCoverByAltitude
    public var condition: WeatherCondition
    public var symbolName: String
    public var dewPoint: Measurement<UnitTemperature>
    public var humidity: Double
    public var isDaylight: Bool
    public var precipitation: Precipitation
    public var precipitationChance: Double
    public var precipitationAmount: Measurement<UnitLength>
    public var snowfallAmount: Measurement<UnitLength>
    public var pressure: Measurement<UnitPressure>
    public var pressureTrend: PressureTrend
    public var temperature: Measurement<UnitTemperature>
    public var apparentTemperature: Measurement<UnitTemperature>
    public var uvIndex: UVIndex
    public var visibility: Measurement<UnitLength>
    public var wind: Wind
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension HourWeather: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension HourWeather: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension HourWeather: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension HourWeather: Sendable {}

// MARK: - DayPartForecast

/// A previsão de uma parte do dia (dia, noite ou o resto do dia).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DayPartForecast {
    public var cloudCover: Double
    public var cloudCoverByAltitude: CloudCoverByAltitude
    public var condition: WeatherCondition
    public var highTemperature: Measurement<UnitTemperature>
    public var lowTemperature: Measurement<UnitTemperature>
    public var precipitation: Precipitation
    public var precipitationAmountByType: PrecipitationAmountByType
    public var precipitationChance: Double
    public var maximumHumidity: Double
    public var minimumHumidity: Double
    public var maximumVisibility: Measurement<UnitLength>
    public var minimumVisibility: Measurement<UnitLength>
    public var wind: Wind
    public var highWindSpeed: Measurement<UnitSpeed>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension DayPartForecast: Sendable {}

// o DayWeather (Equatable, Codable) guarda três DayPartForecast: no WeatherKit da Apple essas conformidades existem
// (ficam fora do .swiftinterface); aqui são públicas
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension DayPartForecast: Equatable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension DayPartForecast: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension DayPartForecast: Codable {}

// MARK: - DayWeather

/// A previsão de um dia.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct DayWeather {
    public var date: Date
    public var condition: WeatherCondition
    public var symbolName: String
    public var highTemperature: Measurement<UnitTemperature>
    public var highTemperatureTime: Date?
    public var lowTemperature: Measurement<UnitTemperature>
    public var lowTemperatureTime: Date?
    public var maximumHumidity: Double
    public var minimumHumidity: Double
    public var precipitation: Precipitation
    public var precipitationChance: Double

    /// a chuva do dia (o nome antigo do rainfallAmount)
    public var precipitationAmount: Measurement<UnitLength> {
        return rainfallAmount
    }

    public var rainfallAmount: Measurement<UnitLength>
    public var snowfallAmount: Measurement<UnitLength>
    public var precipitationAmountByType: PrecipitationAmountByType
    public var sun: SunEvents
    public var moon: MoonEvents
    public var uvIndex: UVIndex
    public var maximumVisibility: Double
    public var minimumVisibility: Double
    public var wind: Wind
    public var highWindSpeed: Measurement<UnitSpeed>?
    public var daytimeForecast: DayPartForecast
    public var overnightForecast: DayPartForecast
    public var restOfDayForecast: DayPartForecast?
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension DayWeather: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension DayWeather: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension DayWeather: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension DayWeather: Sendable {}

// MARK: - CurrentWeather

/// O tempo agora.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct CurrentWeather {
    public var date: Date
    public var cloudCover: Double
    public var cloudCoverByAltitude: CloudCoverByAltitude
    public var condition: WeatherCondition
    public var symbolName: String
    public var dewPoint: Measurement<UnitTemperature>
    public var humidity: Double
    public var precipitationIntensity: Measurement<UnitSpeed>
    public var pressure: Measurement<UnitPressure>
    public var pressureTrend: PressureTrend
    public var isDaylight: Bool
    public var temperature: Measurement<UnitTemperature>
    public var apparentTemperature: Measurement<UnitTemperature>
    public var uvIndex: UVIndex
    public var visibility: Measurement<UnitLength>
    public var wind: Wind
    public var metadata: WeatherMetadata
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension CurrentWeather: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension CurrentWeather: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension CurrentWeather: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension CurrentWeather: Sendable {}

// MARK: - WeatherAlert

/// Um alerta de tempo severo emitido por uma agência local.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct WeatherAlert {
    public var detailsURL: URL
    public var source: String
    public var summary: String
    public var region: String?
    public var severity: WeatherSeverity
    public var metadata: WeatherMetadata
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAlert: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAlert: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAlert: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAlert: Sendable {}

// MARK: - Forecast

/// Uma previsão: a lista de valores por minuto, hora ou dia, e os metadados do pedido.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct Forecast<Element>: RandomAccessCollection, Codable, Equatable
    where Element: Decodable, Element: Encodable, Element: Equatable, Element: Sendable {
    public typealias Index = Int

    public var forecast: [Element]
    public var metadata: WeatherMetadata

    internal init(forecast: [Element], metadata: WeatherMetadata) {
        self.forecast = forecast
        self.metadata = metadata
    }

    public var startIndex: Forecast<Element>.Index { forecast.startIndex }
    public var endIndex: Forecast<Element>.Index { forecast.endIndex }
    public subscript(position: Forecast<Element>.Index) -> Element { forecast[position] }

    public static func == (a: Forecast<Element>, b: Forecast<Element>) -> Bool {
        a.forecast == b.forecast && a.metadata == b.metadata
    }

    internal enum _WKChaves: String, CodingKey {
        case forecast
        case metadata
    }

    // as duas formas (a genérica e as das extensões de HourWeather/DayWeather) passam por aqui
    internal func _wkCodificar(_ encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(forecast, forKey: .forecast)
        try c.encode(metadata, forKey: .metadata)
    }

    internal static func _wkDecodificar(_ decoder: any Decoder) throws -> Forecast<Element> {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        return Forecast<Element>(forecast: try c.decode([Element].self, forKey: .forecast),
                                 metadata: try c.decode(WeatherMetadata.self, forKey: .metadata))
    }

    public func encode(to encoder: any Encoder) throws {
        try _wkCodificar(encoder)
    }

    public init(from decoder: any Decoder) throws {
        self = try Forecast<Element>._wkDecodificar(decoder)
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Forecast: Sendable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Forecast where Element == MinuteWeather {
    /// Um resumo da próxima hora: quando a precipitação começa ou para. Conta como precipitação o minuto com tipo
    /// diferente de .none e chance de pelo menos 50%.
    public var summary: String {
        func chove(_ m: MinuteWeather) -> Bool {
            m.precipitation != Precipitation.none && m.precipitationChance >= 0.5
        }
        guard let primeiro = forecast.first else { return "No precipitation for the hour." }
        guard let inicio = forecast.firstIndex(where: chove) else { return "No precipitation for the hour." }
        let tipo = forecast[inicio].precipitation.description
        if inicio == forecast.startIndex {
            if let fim = forecast[inicio...].firstIndex(where: { !chove($0) }) {
                let minutos = Int((forecast[fim].date.timeIntervalSince(primeiro.date) / 60).rounded())
                return "\(tipo) stopping in \(minutos) min."
            }
            return "\(tipo) for the hour."
        }
        let minutos = Int((forecast[inicio].date.timeIntervalSince(primeiro.date) / 60).rounded())
        return "\(tipo) starting in \(minutos) min."
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Forecast {
    public static func == (lhs: Forecast<MinuteWeather>, rhs: Forecast<MinuteWeather>) -> Bool {
        lhs.forecast == rhs.forecast && lhs.metadata == rhs.metadata
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Forecast where Element == HourWeather {
    public init(from decoder: any Decoder) throws {
        self = try Forecast<HourWeather>._wkDecodificar(decoder)
    }

    public func encode(to encoder: any Encoder) throws {
        try _wkCodificar(encoder)
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Forecast where Element == DayWeather {
    public init(from decoder: any Decoder) throws {
        self = try Forecast<DayWeather>._wkDecodificar(decoder)
    }

    public func encode(to encoder: any Encoder) throws {
        try _wkCodificar(encoder)
    }
}

// MARK: - Weather

/// Todos os conjuntos de dados de um local de uma vez.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct Weather {
    public var currentWeather: CurrentWeather
    public var minuteForecast: Forecast<MinuteWeather>?
    public var hourlyForecast: Forecast<HourWeather>
    public var dailyForecast: Forecast<DayWeather>
    public var weatherAlerts: [WeatherAlert]?
    public var availability: WeatherAvailability
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Weather: Equatable {
    public static func == (a: Weather, b: Weather) -> Bool {
        a.currentWeather == b.currentWeather && a.minuteForecast == b.minuteForecast
            && a.hourlyForecast == b.hourlyForecast && a.dailyForecast == b.dailyForecast
            && a.weatherAlerts == b.weatherAlerts && a.availability == b.availability
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Weather: Codable {
    internal enum _WKChaves: String, CodingKey {
        case currentWeather
        case minuteForecast
        case hourlyForecast
        case dailyForecast
        case weatherAlerts
        case availability
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(currentWeather, forKey: .currentWeather)
        try c.encodeIfPresent(minuteForecast, forKey: .minuteForecast)
        try c.encode(hourlyForecast, forKey: .hourlyForecast)
        try c.encode(dailyForecast, forKey: .dailyForecast)
        try c.encodeIfPresent(weatherAlerts, forKey: .weatherAlerts)
        try c.encode(availability, forKey: .availability)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        currentWeather = try c.decode(CurrentWeather.self, forKey: .currentWeather)
        minuteForecast = try c.decodeIfPresent(Forecast<MinuteWeather>.self, forKey: .minuteForecast)
        hourlyForecast = try c.decode(Forecast<HourWeather>.self, forKey: .hourlyForecast)
        dailyForecast = try c.decode(Forecast<DayWeather>.self, forKey: .dailyForecast)
        weatherAlerts = try c.decodeIfPresent([WeatherAlert].self, forKey: .weatherAlerts)
        availability = try c.decode(WeatherAvailability.self, forKey: .availability)
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Weather: Sendable {}

// MARK: - WeatherChanges

/// As mudanças previstas para os próximos dias.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct WeatherChanges: RandomAccessCollection {
    public typealias Element = WeatherChange
    public typealias Index = Int

    public var changes: [WeatherChange]
    public var metadata: WeatherMetadata

    public var startIndex: WeatherChanges.Index { changes.startIndex }
    public var endIndex: WeatherChanges.Index { changes.endIndex }
    public subscript(position: WeatherChanges.Index) -> WeatherChanges.Element { changes[position] }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChanges: Equatable {
    public static func == (a: WeatherChanges, b: WeatherChanges) -> Bool {
        a.changes == b.changes && a.metadata == b.metadata
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChanges: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(changes)
        hasher.combine(metadata)
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChanges: Codable {
    internal enum _WKChaves: String, CodingKey {
        case changes
        case metadata
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(changes, forKey: .changes)
        try c.encode(metadata, forKey: .metadata)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        changes = try c.decode([WeatherChange].self, forKey: .changes)
        metadata = try c.decode(WeatherMetadata.self, forKey: .metadata)
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChanges: Sendable {}

// MARK: - tendências e comparações históricas

/// A linha de base de uma comparação: a média histórica de um valor desde uma data.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct TrendBaseline<Dimension>: Codable, Equatable where Dimension: Foundation.Dimension {
    public enum Kind: Codable, Equatable, Hashable {
        case mean
    }

    public let kind: TrendBaseline<Dimension>.Kind
    public let value: Measurement<Dimension>
    public let startDate: Date
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension TrendBaseline: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension TrendBaseline: Sendable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension TrendBaseline.Kind: Sendable {}

/// Um valor atual comparado com a linha de base.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct Trend<Dimension>: Codable, Equatable where Dimension: Foundation.Dimension {
    public var baseline: TrendBaseline<Dimension>
    public var currentValue: Measurement<Dimension>
    public var deviation: Deviation
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension Trend: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension Trend: Sendable {}

/// Uma comparação com o histórico do local.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public enum HistoricalComparison: Codable, Equatable {
    case highTemperature(Trend<UnitTemperature>)
    case lowTemperature(Trend<UnitTemperature>)
    case precipitationAmount(Trend<UnitLength>)
    case snowfallAmount(Trend<UnitLength>)
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension HistoricalComparison: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension HistoricalComparison: Sendable {}

/// As comparações históricas de um local.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct HistoricalComparisons: Codable, Equatable, RandomAccessCollection {
    public typealias Element = HistoricalComparison
    public typealias Index = Int

    public var comparisons: [HistoricalComparison]
    public var metadata: WeatherMetadata

    public var startIndex: HistoricalComparisons.Index { comparisons.startIndex }
    public var endIndex: HistoricalComparisons.Index { comparisons.endIndex }
    public subscript(position: HistoricalComparisons.Index) -> HistoricalComparisons.Element { comparisons[position] }

    public static func == (a: HistoricalComparisons, b: HistoricalComparisons) -> Bool {
        a.comparisons == b.comparisons && a.metadata == b.metadata
    }

    internal enum _WKChaves: String, CodingKey {
        case comparisons
        case metadata
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(comparisons, forKey: .comparisons)
        try c.encode(metadata, forKey: .metadata)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        comparisons = try c.decode([HistoricalComparison].self, forKey: .comparisons)
        metadata = try c.decode(WeatherMetadata.self, forKey: .metadata)
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension HistoricalComparisons: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(comparisons)
        hasher.combine(metadata)
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension HistoricalComparisons: Sendable {}

/// Os percentis 10, 50 e 90 de um valor.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct Percentiles<Dimension>: Codable, Equatable, Sendable where Dimension: Foundation.Dimension {
    public var p10: Measurement<Dimension>
    public var p50: Measurement<Dimension>
    public var p90: Measurement<Dimension>
}

// MARK: - estatísticas e resumos (valores)

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DayTemperatureStatistics: Codable, Equatable, Sendable {
    public var day: Int
    public var averageLowTemperature: Measurement<UnitTemperature>
    public var averageHighTemperature: Measurement<UnitTemperature>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DayPrecipitationStatistics: Codable, Equatable, Sendable {
    public var day: Int
    public var averagePrecipitationProbability: Double
    public var averagePrecipitationAmount: Measurement<UnitLength>
    public var averageSnowfallAmount: Measurement<UnitLength>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct MonthTemperatureStatistics: Codable, Equatable, Sendable {
    public var month: Int
    public var averageLowTemperature: Measurement<UnitTemperature>
    public var averageHighTemperature: Measurement<UnitTemperature>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct MonthPrecipitationStatistics: Codable, Equatable, Sendable {
    public var month: Int
    public var averagePrecipitationProbability: Double
    public var averagePrecipitationAmount: Measurement<UnitLength>
    public var averageSnowfallAmount: Measurement<UnitLength>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct HourTemperatureStatistics: Codable, Equatable, Sendable {
    public var hour: Int
    public var percentiles: Percentiles<UnitTemperature>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DayTemperatureSummary: Codable, Equatable, Sendable {
    public var date: Date
    public var lowTemperature: Measurement<UnitTemperature>
    public var highTemperature: Measurement<UnitTemperature>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DayPrecipitationSummary: Codable, Equatable, Sendable {
    public var date: Date
    public var precipitationAmount: Measurement<UnitLength>
    public var snowfallAmount: Measurement<UnitLength>
}

// MARK: - estatísticas e resumos (coleções)

/// As estatísticas por hora do ano de um local.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct HourlyWeatherStatistics<T>: Codable, Equatable, Sendable, RandomAccessCollection
    where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    public typealias Element = T
    public typealias Index = Int

    public var hours: [T]
    public var baselineStartDate: Date
    public var metadata: WeatherMetadata

    public var startIndex: HourlyWeatherStatistics<T>.Index { hours.startIndex }
    public var endIndex: HourlyWeatherStatistics<T>.Index { hours.endIndex }
    public subscript(position: HourlyWeatherStatistics<T>.Index) -> HourlyWeatherStatistics<T>.Element { hours[position] }

    public static func == (a: HourlyWeatherStatistics<T>, b: HourlyWeatherStatistics<T>) -> Bool {
        a.hours == b.hours && a.baselineStartDate == b.baselineStartDate && a.metadata == b.metadata
    }

    internal enum _WKChaves: String, CodingKey {
        case hours
        case baselineStartDate
        case metadata
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(hours, forKey: .hours)
        try c.encode(baselineStartDate, forKey: .baselineStartDate)
        try c.encode(metadata, forKey: .metadata)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        hours = try c.decode([T].self, forKey: .hours)
        baselineStartDate = try c.decode(Date.self, forKey: .baselineStartDate)
        metadata = try c.decode(WeatherMetadata.self, forKey: .metadata)
    }
}

/// As estatísticas por dia do ano de um local.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DailyWeatherStatistics<T>: Codable, Equatable, Sendable, RandomAccessCollection
    where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    public typealias Element = T
    public typealias Index = Int

    public var days: [T]
    public var baselineStartDate: Date
    public var metadata: WeatherMetadata

    public var startIndex: DailyWeatherStatistics<T>.Index { days.startIndex }
    public var endIndex: DailyWeatherStatistics<T>.Index { days.endIndex }
    public subscript(position: DailyWeatherStatistics<T>.Index) -> DailyWeatherStatistics<T>.Element { days[position] }

    public static func == (a: DailyWeatherStatistics<T>, b: DailyWeatherStatistics<T>) -> Bool {
        a.days == b.days && a.baselineStartDate == b.baselineStartDate && a.metadata == b.metadata
    }

    internal enum _WKChaves: String, CodingKey {
        case days
        case baselineStartDate
        case metadata
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(days, forKey: .days)
        try c.encode(baselineStartDate, forKey: .baselineStartDate)
        try c.encode(metadata, forKey: .metadata)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        days = try c.decode([T].self, forKey: .days)
        baselineStartDate = try c.decode(Date.self, forKey: .baselineStartDate)
        metadata = try c.decode(WeatherMetadata.self, forKey: .metadata)
    }
}

/// As estatísticas por mês de um local.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct MonthlyWeatherStatistics<T>: Codable, Equatable, Sendable, RandomAccessCollection
    where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    public typealias Element = T
    public typealias Index = Int

    public var months: [T]
    public var baselineStartDate: Date
    public var metadata: WeatherMetadata

    public var startIndex: MonthlyWeatherStatistics<T>.Index { months.startIndex }
    public var endIndex: MonthlyWeatherStatistics<T>.Index { months.endIndex }
    public subscript(position: MonthlyWeatherStatistics<T>.Index) -> MonthlyWeatherStatistics<T>.Element { months[position] }

    public static func == (a: MonthlyWeatherStatistics<T>, b: MonthlyWeatherStatistics<T>) -> Bool {
        a.months == b.months && a.baselineStartDate == b.baselineStartDate && a.metadata == b.metadata
    }

    internal enum _WKChaves: String, CodingKey {
        case months
        case baselineStartDate
        case metadata
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(months, forKey: .months)
        try c.encode(baselineStartDate, forKey: .baselineStartDate)
        try c.encode(metadata, forKey: .metadata)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        months = try c.decode([T].self, forKey: .months)
        baselineStartDate = try c.decode(Date.self, forKey: .baselineStartDate)
        metadata = try c.decode(WeatherMetadata.self, forKey: .metadata)
    }
}

/// O resumo observado de cada dia de um intervalo.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DailyWeatherSummary<T>: Codable, Equatable, Sendable, RandomAccessCollection
    where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    public typealias Element = T
    public typealias Index = Int

    public var days: [T]
    public var metadata: WeatherMetadata

    public var startIndex: DailyWeatherSummary<T>.Index { days.startIndex }
    public var endIndex: DailyWeatherSummary<T>.Index { days.endIndex }
    public subscript(position: DailyWeatherSummary<T>.Index) -> DailyWeatherSummary<T>.Element { days[position] }

    public static func == (a: DailyWeatherSummary<T>, b: DailyWeatherSummary<T>) -> Bool {
        a.days == b.days && a.metadata == b.metadata
    }

    internal enum _WKChaves: String, CodingKey {
        case days
        case metadata
    }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: _WKChaves.self)
        try c.encode(days, forKey: .days)
        try c.encode(metadata, forKey: .metadata)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: _WKChaves.self)
        days = try c.decode([T].self, forKey: .days)
        metadata = try c.decode(WeatherMetadata.self, forKey: .metadata)
    }
}
