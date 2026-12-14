// mOS — overlay Swift do WeatherKit: o WeatherError, a WeatherAttribution, os WeatherMetadata, as consultas
// (WeatherQuery e as de estatísticas e resumos) e o WeatherService. Assinaturas do WeatherKit.swiftinterface do SDK;
// código do mOS.
//
// Como num Mac sem o serviço: o WeatherKit da Apple busca os dados no servidor de clima da Apple com um token que só
// existe para apps assinados com o entitlement com.apple.developer.weatherkit. O mOS não tem esse serviço nem o
// token, então toda chamada do WeatherService termina com WeatherError.permissionDenied, o erro documentado para
// "o app não tem permissão de usar o serviço". Nada aqui inventa previsão.
import Foundation

// MARK: - WeatherError

/// Os erros do WeatherService.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public enum WeatherError: LocalizedError {
    case permissionDenied
    case unknown

    public var errorDescription: String? {
        switch self {
        case .permissionDenied: return "The app doesn't have permission to use WeatherKit."
        case .unknown: return "An unknown error occurred."
        }
    }

    public var failureReason: String? {
        switch self {
        case .permissionDenied: return "The WeatherKit service is not available to this app."
        case .unknown: return nil
        }
    }

    public var helpAnchor: String? { nil }

    public var recoverySuggestion: String? {
        switch self {
        case .permissionDenied: return "Check that the app has the WeatherKit capability."
        case .unknown: return nil
        }
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherError: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherError: Hashable {}

/// o erro de toda consulta: não há serviço de clima nem token do WeatherKit no mOS
internal func _wkSemServico() -> WeatherError { .permissionDenied }

// MARK: - WeatherAttribution

/// A atribuição que o app tem de mostrar junto com os dados de clima.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct WeatherAttribution {
    internal var _serviceName: String
    internal var _legalPageURL: URL
    internal var _squareMarkURL: URL
    internal var _combinedMarkDarkURL: URL
    internal var _combinedMarkLightURL: URL
    internal var _legalAttributionText: String

    public var serviceName: String {
        get { _serviceName }
        set { _serviceName = newValue }
    }

    public var legalPageURL: URL {
        get { _legalPageURL }
        set { _legalPageURL = newValue }
    }

    public var squareMarkURL: URL {
        get { _squareMarkURL }
        set { _squareMarkURL = newValue }
    }

    public var combinedMarkDarkURL: URL {
        get { _combinedMarkDarkURL }
        set { _combinedMarkDarkURL = newValue }
    }

    public var combinedMarkLightURL: URL {
        get { _combinedMarkLightURL }
        set { _combinedMarkLightURL = newValue }
    }

    public var legalAttributionText: String { _legalAttributionText }

    internal enum CodingKeys: String, CodingKey {
        case _serviceName = "serviceName"
        case _legalPageURL = "legalPageURL"
        case _squareMarkURL = "squareMarkURL"
        case _combinedMarkDarkURL = "combinedMarkDarkURL"
        case _combinedMarkLightURL = "combinedMarkLightURL"
        case _legalAttributionText = "legalAttributionText"
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAttribution: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAttribution: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAttribution: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAttribution: Sendable {}

// MARK: - WeatherMetadata

/// Os metadados de um conjunto de dados: quando foi gerado, quando vence e de que local é.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct WeatherMetadata {
    public var date: Date
    public var expirationDate: Date
    internal var latitude: Double
    internal var longitude: Double

    /// O local dos dados. O CLLocation do libSystem (vscode_fwclasses.c) ainda não guarda coordenadas, então o objeto
    /// devolvido é um CLLocation sem dados; a latitude e a longitude ficam nos metadados e vão no Codable.
    public var location: CLLocation { CLLocation() }

    internal enum CodingKeys: String, CodingKey {
        case date
        case expirationDate
        case latitude
        case longitude
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherMetadata: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherMetadata: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherMetadata: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherMetadata: Sendable {}

// MARK: - consultas

/// Um conjunto de dados que o WeatherService pode buscar.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct WeatherQuery<T> {
    /// o nome do conjunto (current, minute, hourly, daily, alerts, availability, changes, historicalComparisons)
    internal var _conjunto: String
    internal var _inicio: Date?
    internal var _fim: Date?

    internal init(_conjunto: String, _inicio: Date? = nil, _fim: Date? = nil) {
        self._conjunto = _conjunto
        self._inicio = _inicio
        self._fim = _fim
    }

    public static var current: WeatherQuery<CurrentWeather> { WeatherQuery<CurrentWeather>(_conjunto: "current") }
    public static var minute: WeatherQuery<Forecast<MinuteWeather>?> {
        WeatherQuery<Forecast<MinuteWeather>?>(_conjunto: "minute")
    }
    public static var hourly: WeatherQuery<Forecast<HourWeather>> {
        WeatherQuery<Forecast<HourWeather>>(_conjunto: "hourly")
    }
    public static var daily: WeatherQuery<Forecast<DayWeather>> {
        WeatherQuery<Forecast<DayWeather>>(_conjunto: "daily")
    }
    public static var alerts: WeatherQuery<[WeatherAlert]?> { WeatherQuery<[WeatherAlert]?>(_conjunto: "alerts") }
    public static var availability: WeatherQuery<WeatherAvailability> {
        WeatherQuery<WeatherAvailability>(_conjunto: "availability")
    }
    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    public static var changes: WeatherQuery<WeatherChanges?> { WeatherQuery<WeatherChanges?>(_conjunto: "changes") }
    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    public static var historicalComparisons: WeatherQuery<HistoricalComparisons?> {
        WeatherQuery<HistoricalComparisons?>(_conjunto: "historicalComparisons")
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherQuery where T == Forecast<DayWeather> {
    public static func daily(startDate: Date, endDate: Date) -> WeatherQuery<T> {
        WeatherQuery<T>(_conjunto: "daily", _inicio: startDate, _fim: endDate)
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherQuery where T == Forecast<HourWeather> {
    public static func hourly(startDate: Date, endDate: Date) -> WeatherQuery<T> {
        WeatherQuery<T>(_conjunto: "hourly", _inicio: startDate, _fim: endDate)
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherQuery: Sendable {}

/// As estatísticas diárias do histórico (temperatura ou precipitação).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DailyWeatherStatisticsQuery<T> where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    internal var _conjunto: String

    public static var temperature: DailyWeatherStatisticsQuery<DayTemperatureStatistics> {
        DailyWeatherStatisticsQuery<DayTemperatureStatistics>(_conjunto: "temperature")
    }
    public static var precipitation: DailyWeatherStatisticsQuery<DayPrecipitationStatistics> {
        DailyWeatherStatisticsQuery<DayPrecipitationStatistics>(_conjunto: "precipitation")
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension DailyWeatherStatisticsQuery: Sendable {}

/// As estatísticas mensais do histórico (temperatura ou precipitação).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct MonthlyWeatherStatisticsQuery<T> where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    internal var _conjunto: String

    public static var temperature: MonthlyWeatherStatisticsQuery<MonthTemperatureStatistics> {
        MonthlyWeatherStatisticsQuery<MonthTemperatureStatistics>(_conjunto: "temperature")
    }
    public static var precipitation: MonthlyWeatherStatisticsQuery<MonthPrecipitationStatistics> {
        MonthlyWeatherStatisticsQuery<MonthPrecipitationStatistics>(_conjunto: "precipitation")
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension MonthlyWeatherStatisticsQuery: Sendable {}

/// O resumo observado de cada dia (temperatura ou precipitação).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct DailyWeatherSummaryQuery<T> where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    internal var _conjunto: String

    public static var temperature: DailyWeatherSummaryQuery<DayTemperatureSummary> {
        DailyWeatherSummaryQuery<DayTemperatureSummary>(_conjunto: "temperature")
    }
    public static var precipitation: DailyWeatherSummaryQuery<DayPrecipitationSummary> {
        DailyWeatherSummaryQuery<DayPrecipitationSummary>(_conjunto: "precipitation")
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension DailyWeatherSummaryQuery: Sendable {}

/// As estatísticas por hora do histórico (temperatura).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct HourlyWeatherStatisticsQuery<T> where T: Decodable, T: Encodable, T: Equatable, T: Sendable {
    internal var _conjunto: String

    public static var temperature: HourlyWeatherStatisticsQuery<HourTemperatureStatistics> {
        HourlyWeatherStatisticsQuery<HourTemperatureStatistics>(_conjunto: "temperature")
    }
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension HourlyWeatherStatisticsQuery: Sendable {}

// MARK: - WeatherService

/// O ponto de entrada das consultas de clima. No mOS toda consulta lança WeatherError.permissionDenied (não há o
/// serviço de clima nem o token do entitlement do WeatherKit; ver o topo do arquivo).
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
final public class WeatherService: @unchecked Sendable {
    public static let shared: WeatherService = WeatherService()

    /// init designado para sair também o ponto de entrada de inicialização (fc) que o SDK exporta
    public init() {}

    /// a atribuição também vem do servidor de clima
    final public var attribution: WeatherAttribution {
        get async throws { throw _wkSemServico() }
    }

    final public func weather(for location: CLLocation) async throws -> Weather {
        throw _wkSemServico()
    }

    @preconcurrency
    final public func weather<T>(for location: CLLocation, including dataSet: WeatherQuery<T>) async throws -> T
        where T: Sendable {
        throw _wkSemServico()
    }

    @preconcurrency
    final public func weather<T1, T2>(for location: CLLocation, including dataSet1: WeatherQuery<T1>,
                                      _ dataSet2: WeatherQuery<T2>) async throws -> (T1, T2)
        where T1: Sendable, T2: Sendable {
        throw _wkSemServico()
    }

    @preconcurrency
    final public func weather<T1, T2, T3>(for location: CLLocation, including dataSet1: WeatherQuery<T1>,
                                          _ dataSet2: WeatherQuery<T2>,
                                          _ dataSet3: WeatherQuery<T3>) async throws -> (T1, T2, T3)
        where T1: Sendable, T2: Sendable, T3: Sendable {
        throw _wkSemServico()
    }

    @preconcurrency
    final public func weather<T1, T2, T3, T4>(for location: CLLocation, including dataSet1: WeatherQuery<T1>,
                                              _ dataSet2: WeatherQuery<T2>, _ dataSet3: WeatherQuery<T3>,
                                              _ dataSet4: WeatherQuery<T4>) async throws -> (T1, T2, T3, T4)
        where T1: Sendable, T2: Sendable, T3: Sendable, T4: Sendable {
        throw _wkSemServico()
    }

    @preconcurrency
    final public func weather<T1, T2, T3, T4, T5>(for location: CLLocation, including dataSet1: WeatherQuery<T1>,
                                                  _ dataSet2: WeatherQuery<T2>, _ dataSet3: WeatherQuery<T3>,
                                                  _ dataSet4: WeatherQuery<T4>,
                                                  _ dataSet5: WeatherQuery<T5>) async throws -> (T1, T2, T3, T4, T5)
        where T1: Sendable, T2: Sendable, T3: Sendable, T4: Sendable, T5: Sendable {
        throw _wkSemServico()
    }

    @preconcurrency
    final public func weather<T1, T2, T3, T4, T5, T6>(for location: CLLocation,
                                                      including dataSet1: WeatherQuery<T1>,
                                                      _ dataSet2: WeatherQuery<T2>, _ dataSet3: WeatherQuery<T3>,
                                                      _ dataSet4: WeatherQuery<T4>, _ dataSet5: WeatherQuery<T5>,
                                                      _ dataSet6: WeatherQuery<T6>) async throws
        -> (T1, T2, T3, T4, T5, T6)
        where T1: Sendable, T2: Sendable, T3: Sendable, T4: Sendable, T5: Sendable, T6: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 17.0, macOS 14.0, tvOS 17.0, watchOS 10.0, visionOS 1.0, *)
    @preconcurrency
    final public func weather<each T>(for location: CLLocation,
                                      including dataSet: repeat WeatherQuery<each T>) async throws -> (repeat each T)
        where repeat each T: Sendable {
        throw _wkSemServico()
    }

    // ---- estatísticas e resumos do histórico (macOS 15)

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func dailyStatistics<each T>(for location: CLLocation, forDaysIn interval: DateInterval,
                                              including dataSets: repeat DailyWeatherStatisticsQuery<each T>)
        async throws -> (repeat DailyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func dailyStatistics<each T>(for location: CLLocation,
                                              including dataSets: repeat DailyWeatherStatisticsQuery<each T>)
        async throws -> (repeat DailyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func dailyStatistics<each T>(for location: CLLocation, startDay: Int, endDay: Int,
                                              including dataSets: repeat DailyWeatherStatisticsQuery<each T>)
        async throws -> (repeat DailyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func dailySummary<each T>(for location: CLLocation, forDaysIn interval: DateInterval,
                                           including dataSets: repeat DailyWeatherSummaryQuery<each T>)
        async throws -> (repeat DailyWeatherSummary<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func dailySummary<each T>(for location: CLLocation,
                                           including dataSets: repeat DailyWeatherSummaryQuery<each T>)
        async throws -> (repeat DailyWeatherSummary<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func hourlyStatistics<each T>(for location: CLLocation, forHoursIn interval: DateInterval,
                                               including dataSets: repeat HourlyWeatherStatisticsQuery<each T>)
        async throws -> (repeat HourlyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func hourlyStatistics<each T>(for location: CLLocation,
                                               including dataSets: repeat HourlyWeatherStatisticsQuery<each T>)
        async throws -> (repeat HourlyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func hourlyStatistics<each T>(for location: CLLocation, startHour: Int, endHour: Int,
                                               including dataSets: repeat HourlyWeatherStatisticsQuery<each T>)
        async throws -> (repeat HourlyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func monthlyStatistics<each T>(for location: CLLocation,
                                                including dataSets: repeat MonthlyWeatherStatisticsQuery<each T>)
        async throws -> (repeat MonthlyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func monthlyStatistics<each T>(for location: CLLocation, forMonthsIn interval: DateInterval,
                                                including dataSets: repeat MonthlyWeatherStatisticsQuery<each T>)
        async throws -> (repeat MonthlyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }

    @available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
    final public func monthlyStatistics<each T>(for location: CLLocation, startMonth: Int, endMonth: Int,
                                                including dataSets: repeat MonthlyWeatherStatisticsQuery<each T>)
        async throws -> (repeat MonthlyWeatherStatistics<each T>)
        where repeat each T: Decodable, repeat each T: Encodable, repeat each T: Equatable, repeat each T: Sendable {
        throw _wkSemServico()
    }
}
