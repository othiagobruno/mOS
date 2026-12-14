// mOS — overlay Swift do WeatherKit (no SDK da Apple ele mora no próprio binário do framework,
// /System/Library/Frameworks/WeatherKit.framework/Versions/A/WeatherKit). As assinaturas são as do
// WeatherKit.swiftinterface do SDK, para os nomes mangled saírem iguais; o código é do mOS.
// Este arquivo: os tipos pequenos de valor (condição, precipitação, pressão, severidade, fase da lua, índice UV,
// vento, disponibilidade, desvio, mudanças, nuvens, sol, lua, neve e precipitação por tipo). As previsões estão em
// WeatherKitOnda6Previsao.swift e o serviço, as consultas, o erro, a atribuição e os metadados em
// WeatherKitOnda6Servico.swift.
//
// Os textos de description/accessibilityDescription saem em inglês (a localização de desenvolvimento do framework):
// o mOS não tem as tabelas .strings do WeatherKit.
import Foundation

/// "mostlyClear" -> "Mostly Clear": o nome do caso em palavras, com a inicial de cada uma em maiúscula
internal func _wkTitulo(_ nome: String) -> String {
    var saida = ""
    var primeiro = true
    for c in nome {
        if primeiro {
            saida += c.uppercased()
            primeiro = false
        } else if c.isUppercase {
            saida += " "
            saida.append(c)
        } else {
            saida.append(c)
        }
    }
    return saida
}

// MARK: - WeatherCondition

/// A condição do tempo (céu limpo, chuva, neve...).
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public enum WeatherCondition: String, CaseIterable, CustomStringConvertible, Hashable {
    case blizzard
    case blowingDust
    case blowingSnow
    case breezy
    case clear
    case cloudy
    case drizzle
    case flurries
    case foggy
    case freezingDrizzle
    case freezingRain
    case frigid
    case hail
    case haze
    case heavyRain
    case heavySnow
    case hot
    case hurricane
    case isolatedThunderstorms
    case mostlyClear
    case mostlyCloudy
    case partlyCloudy
    case rain
    case scatteredThunderstorms
    case sleet
    case smoky
    case snow
    case strongStorms
    case sunFlurries
    case sunShowers
    case thunderstorms
    case tropicalStorm
    case windy
    case wintryMix

    public var description: String { _wkTitulo(rawValue) }
    public var accessibilityDescription: String { description }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherCondition: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherCondition: Sendable {}

// MARK: - Precipitation

/// O tipo de precipitação.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public enum Precipitation: String, CaseIterable, CustomStringConvertible, Hashable {
    case none
    case hail
    case mixed
    case rain
    case sleet
    case snow

    public var description: String {
        switch self {
        case .none: return "No Precipitation"
        case .mixed: return "Wintry Mix"
        default: return _wkTitulo(rawValue)
        }
    }
    public var accessibilityDescription: String { description }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Precipitation: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Precipitation: Sendable {}

// MARK: - PressureTrend

/// A tendência da pressão atmosférica.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public enum PressureTrend: String, CaseIterable, CustomStringConvertible, Hashable {
    case rising
    case falling
    case steady

    public var description: String { _wkTitulo(rawValue) }
    public var accessibilityDescription: String { description }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension PressureTrend: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension PressureTrend: Sendable {}

// MARK: - WeatherSeverity

/// A gravidade de um alerta.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public enum WeatherSeverity: String, CaseIterable, CustomStringConvertible, Hashable {
    case minor
    case moderate
    case severe
    case extreme
    case unknown

    public var description: String { _wkTitulo(rawValue) }
    public var accessibilityDescription: String { description }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherSeverity: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherSeverity: Sendable {}

// MARK: - MoonPhase

/// A fase da lua.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
@frozen public enum MoonPhase: String, CustomStringConvertible, CaseIterable {
    case new
    case waxingCrescent
    case firstQuarter
    case waxingGibbous
    case full
    case waningGibbous
    case lastQuarter
    case waningCrescent

    public var description: String {
        switch self {
        case .new: return "New Moon"
        case .full: return "Full Moon"
        default: return _wkTitulo(rawValue)
        }
    }
    public var accessibilityDescription: String { description }

    /// o nome do SF Symbol da fase (a família moonphase.*)
    public var symbolName: String {
        switch self {
        case .new: return "moonphase.new.moon"
        case .waxingCrescent: return "moonphase.waxing.crescent"
        case .firstQuarter: return "moonphase.first.quarter"
        case .waxingGibbous: return "moonphase.waxing.gibbous"
        case .full: return "moonphase.full.moon"
        case .waningGibbous: return "moonphase.waning.gibbous"
        case .lastQuarter: return "moonphase.last.quarter"
        case .waningCrescent: return "moonphase.waning.crescent"
        }
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MoonPhase: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MoonPhase: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MoonPhase: Sendable {}

// MARK: - UVIndex

/// O índice ultravioleta e a categoria de exposição.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct UVIndex {
    public var value: Int
    public var category: UVIndex.ExposureCategory

    /// As categorias da escala da OMS.
    @frozen public enum ExposureCategory: String, Codable, Comparable, CustomStringConvertible, CaseIterable {
        case low
        case moderate
        case high
        case veryHigh
        case extreme

        /// os valores do índice que caem na categoria (escala da OMS)
        public var rangeValue: ClosedRange<Int> {
            switch self {
            case .low: return 0...2
            case .moderate: return 3...5
            case .high: return 6...7
            case .veryHigh: return 8...10
            case .extreme: return 11...Int.max
            }
        }

        public var description: String { _wkTitulo(rawValue) }
        public var accessibilityDescription: String { description }

        internal var _ordem: Int {
            switch self {
            case .low: return 0
            case .moderate: return 1
            case .high: return 2
            case .veryHigh: return 3
            case .extreme: return 4
            }
        }

        public static func < (lhs: UVIndex.ExposureCategory, rhs: UVIndex.ExposureCategory) -> Bool {
            lhs._ordem < rhs._ordem
        }
    }

    internal init(value: Int, category: UVIndex.ExposureCategory) {
        self.value = value
        self.category = category
    }

    /// a categoria do valor, pela escala
    internal init(value: Int) {
        var cat = UVIndex.ExposureCategory.extreme
        for c in UVIndex.ExposureCategory.allCases where c.rangeValue.contains(value) {
            cat = c
            break
        }
        self.init(value: value, category: cat)
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension UVIndex: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension UVIndex: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension UVIndex: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension UVIndex: Sendable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension UVIndex.ExposureCategory: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension UVIndex.ExposureCategory: Sendable {}

// MARK: - Wind

/// O vento: direção, velocidade e rajada.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct Wind {
    public var compassDirection: Wind.CompassDirection
    public var direction: Measurement<UnitAngle>
    public var speed: Measurement<UnitSpeed>
    public var gust: Measurement<UnitSpeed>?

    /// Os 16 pontos da rosa dos ventos.
    @frozen public enum CompassDirection: String, Codable, CaseIterable, CustomStringConvertible {
        case north
        case northNortheast
        case northeast
        case eastNortheast
        case east
        case eastSoutheast
        case southeast
        case southSoutheast
        case south
        case southSouthwest
        case southwest
        case westSouthwest
        case west
        case westNorthwest
        case northwest
        case northNorthwest

        public var abbreviation: String {
            switch self {
            case .north: return "N"
            case .northNortheast: return "NNE"
            case .northeast: return "NE"
            case .eastNortheast: return "ENE"
            case .east: return "E"
            case .eastSoutheast: return "ESE"
            case .southeast: return "SE"
            case .southSoutheast: return "SSE"
            case .south: return "S"
            case .southSouthwest: return "SSW"
            case .southwest: return "SW"
            case .westSouthwest: return "WSW"
            case .west: return "W"
            case .westNorthwest: return "WNW"
            case .northwest: return "NW"
            case .northNorthwest: return "NNW"
            }
        }

        public var description: String { _wkTitulo(rawValue) }
        public var accessibilityDescription: String { description }

        /// o ponto da rosa mais perto de uma direção em graus (0 = norte, sentido horário)
        internal init(graus: Double) {
            var g = graus.truncatingRemainder(dividingBy: 360)
            if g < 0 { g += 360 }
            let i = Int((g / 22.5).rounded()) % 16
            self = Wind.CompassDirection.allCases[i]
        }
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Wind: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Wind: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Wind: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Wind: Sendable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Wind.CompassDirection: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension Wind.CompassDirection: Sendable {}

// MARK: - WeatherAvailability

/// Que conjuntos de dados existem para um local (previsão por minuto e alertas).
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct WeatherAvailability {
    public var minuteAvailability: WeatherAvailability.AvailabilityKind
    public var alertAvailability: WeatherAvailability.AvailabilityKind

    public enum AvailabilityKind: String, Codable, Hashable, Equatable {
        case available
        case temporarilyUnavailable
        case unsupported
        case unknown
    }
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAvailability: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAvailability: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAvailability: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAvailability: Sendable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension WeatherAvailability.AvailabilityKind: Sendable {}

// MARK: - Deviation

/// Quanto um valor se afasta da média histórica.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public enum Deviation: Codable, Equatable, Hashable {
    case muchHigher
    case higher
    case normal
    case lower
    case muchLower
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension Deviation: Sendable {}

// MARK: - WeatherChange

/// O que muda de um dia para o seguinte (temperaturas e precipitação de dia e de noite).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct WeatherChange {
    @frozen public enum Direction {
        case increase
        case decrease
        case steady
    }

    public var date: Date
    public var highTemperature: WeatherChange.Direction
    public var lowTemperature: WeatherChange.Direction
    public var dayPrecipitationAmount: WeatherChange.Direction
    public var nightPrecipitationAmount: WeatherChange.Direction
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange: Equatable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange: Codable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange: Sendable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange.Direction: Equatable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange.Direction: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange.Direction: Codable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension WeatherChange.Direction: Sendable {}

// MARK: - CloudCoverByAltitude

/// A fração do céu coberta por nuvens baixas, médias e altas (0 a 1).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct CloudCoverByAltitude {
    public var low: Double
    public var medium: Double
    public var high: Double
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension CloudCoverByAltitude: Equatable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension CloudCoverByAltitude: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension CloudCoverByAltitude: Codable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension CloudCoverByAltitude: Sendable {}

// MARK: - SunEvents e MoonEvents

/// Os horários do sol num dia (alvoradas, nascer, meio-dia solar, pôr, crepúsculos e meia-noite solar).
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct SunEvents {
    public var astronomicalDawn: Date?
    public var nauticalDawn: Date?
    public var civilDawn: Date?
    public var sunrise: Date?
    public var solarNoon: Date?
    public var sunset: Date?
    public var civilDusk: Date?
    public var nauticalDusk: Date?
    public var astronomicalDusk: Date?
    public var solarMidnight: Date?
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension SunEvents: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension SunEvents: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension SunEvents: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension SunEvents: Sendable {}

/// A fase da lua e os horários em que ela nasce e se põe.
@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
public struct MoonEvents {
    public var phase: MoonPhase
    public var moonrise: Date?
    public var moonset: Date?
}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MoonEvents: Equatable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MoonEvents: Hashable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MoonEvents: Codable {}

@available(iOS 16.0, macOS 13.0, tvOS 16.0, watchOS 9.0, *)
extension MoonEvents: Sendable {}

// MARK: - SnowfallAmount e PrecipitationAmountByType

/// A neve acumulada: a quantidade esperada, o máximo, o mínimo e os equivalentes em água.
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct SnowfallAmount: Codable, Equatable {
    public var amount: Measurement<UnitLength>
    public var maximum: Measurement<UnitLength>
    public var minimum: Measurement<UnitLength>
    public var amountLiquidEquivalent: Measurement<UnitLength>
    public var maximumLiquidEquivalent: Measurement<UnitLength>
    public var minimumLiquidEquivalent: Measurement<UnitLength>
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension SnowfallAmount: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension SnowfallAmount: Sendable {}

/// A precipitação separada por tipo (granizo, mista, chuva, chuva congelada, total e neve).
@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
public struct PrecipitationAmountByType: Codable, Equatable {
    public var hail: Measurement<UnitLength>
    public var mixed: Measurement<UnitLength>
    public var rainfall: Measurement<UnitLength>
    public var sleet: Measurement<UnitLength>
    public var precipitation: Measurement<UnitLength>
    public var snowfallAmount: SnowfallAmount
}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension PrecipitationAmountByType: Hashable {}

@available(iOS 18.0, macOS 15.0, tvOS 18.0, watchOS 11.0, visionOS 2.0, *)
extension PrecipitationAmountByType: Sendable {}
