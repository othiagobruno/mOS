// mOS — cópia de userland/sdk/openswiftui/swift/Foundation/FormatStyles.swift para o SwiftUI.framework (variante com
// interop ObjC): os estilos de formatação do FoundationInternationalization (ICU) que o OpenSwiftUI usa.
// Datas e números de en/pt/de/fr seguem o mesmo texto que userland/libsystem/fmt_core.inc (teste tools/fmttest.c).
// Não é o ICU inteiro: locale fora desses quatro cai em inglês, e os ~278 símbolos mangled continuam de fora.
// A forma da API é a do Foundation (FormatStyle, DiscreteFormatStyle, Codable).

@_spi(SwiftCorelibsFoundation) import Foundation

// O glifo de imagem adaptativo não vem nem do FoundationInternationalization: fica com ou sem o FI.
extension AttributedString {
    public struct AdaptiveImageGlyph: Hashable, Codable, Sendable {
        public var content: Data
        public init(content: Data = Data()) { self.content = content }
    }
}

// Com o FoundationInternationalization no Foundation (MOS_FI), os estilos abaixo vêm de lá e saem daqui.
#if !MOS_FI

// MARK: - capitalização

public struct FormatStyleCapitalizationContext: Hashable, Codable, Sendable {
    public enum Option: Int, Hashable, Codable, Sendable {
        case unknown, standalone, listItem, beginningOfSentence, middleOfSentence
    }
    public var option: Option
    public init(option: Option) { self.option = option }
    public static var unknown: FormatStyleCapitalizationContext { .init(option: .unknown) }
    public static var standalone: FormatStyleCapitalizationContext { .init(option: .standalone) }
    public static var listItem: FormatStyleCapitalizationContext { .init(option: .listItem) }
    public static var beginningOfSentence: FormatStyleCapitalizationContext { .init(option: .beginningOfSentence) }
    public static var middleOfSentence: FormatStyleCapitalizationContext { .init(option: .middleOfSentence) }
}

// NumberFormatStyleConfiguration.Grouping vem do Foundation (DurationFormat.swift).

// Locale.Language (languageCode, script, region, maximalIdentifier, characterDirection, init(identifier:)) vem do
// Foundation (LocaleLanguage.swift, sobre a ICU); a cópia daqui deixava os membros ambíguos no OpenSwiftUICore.

private func _mosRoundRaw(_ rule: FloatingPointRoundingRule) -> Int {
    switch rule {
    case .toNearestOrEven: 0
    case .toNearestOrAwayFromZero: 1
    case .up: 2
    case .down: 3
    case .towardZero: 4
    case .awayFromZero: 5
    @unknown default: 0
    }
}
private func _mosRound(_ raw: Int) -> FloatingPointRoundingRule {
    switch raw {
    case 1: .toNearestOrAwayFromZero
    case 2: .up
    case 3: .down
    case 4: .towardZero
    case 5: .awayFromZero
    default: .toNearestOrEven
    }
}


// MARK: - números

public struct FloatingPointFormatStyle<Value: BinaryFloatingPoint>: Hashable, Codable, Sendable {
    public var locale: Locale
    public init(locale: Locale = .autoupdatingCurrent) { self.locale = locale }
    public struct Percent: Hashable, Codable, Sendable {
        public var locale: Locale
        public var roundingRaw: Int
        public var increment: Double?
        public init(locale: Locale = .autoupdatingCurrent) {
            self.locale = locale
            self.roundingRaw = 0
            self.increment = nil
        }
        public func rounded(rule: FloatingPointRoundingRule = .toNearestOrEven, increment: Double? = nil) -> Self {
            var copy = self
            copy.roundingRaw = _mosRoundRaw(rule)
            copy.increment = increment
            return copy
        }
        public var attributed: Attributed { Attributed(base: self) }
        public struct Attributed: Hashable, Codable, Sendable {
            public var base: FloatingPointFormatStyle<Value>.Percent
        }
    }
}

extension FloatingPointFormatStyle: FormatStyle {
    public func format(_ value: Value) -> String {
        _mosGrouped(Double(value), frac: 6, trim: true, locale: locale.identifier)
    }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.locale = locale; return copy }
}

extension FloatingPointFormatStyle.Percent: FormatStyle {
    public func format(_ value: Value) -> String {
        var n = Double(value) * 100
        if let increment, increment != 0 {
            n = (n / increment).rounded(_mosRound(roundingRaw)) * increment
        }
        let text = n.rounded() == n ? String(Int(n)) : String(format: "%.1f", n)
        return text + "%"
    }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.locale = locale; return copy }
}

extension FloatingPointFormatStyle.Percent.Attributed: FormatStyle {
    public func format(_ value: Value) -> AttributedString { AttributedString(base.format(value)) }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.base = base.locale(locale); return copy }
}

extension BinaryFloatingPoint {
    public func formatted<S: FormatStyle>(_ format: S) -> S.FormatOutput where S.FormatInput == Self {
        format.format(self)
    }
}

// MARK: - Date.ComponentsFormatStyle.Field

extension Date {
    public struct ComponentsFormatStyle: Hashable, Codable, Sendable {
        public struct Field: Hashable, Codable, Sendable {
            public enum Option: Int, Hashable, Codable, Sendable {
                case year, month, week, day, hour, minute, second
            }
            public var option: Option
            public init(option: Option) { self.option = option }
            public static var year: Field { .init(option: .year) }
            public static var month: Field { .init(option: .month) }
            public static var week: Field { .init(option: .week) }
            public static var day: Field { .init(option: .day) }
            public static var hour: Field { .init(option: .hour) }
            public static var minute: Field { .init(option: .minute) }
            public static var second: Field { .init(option: .second) }
        }
        public struct Style: Hashable, Codable, Sendable {
            public enum Option: Int, Hashable, Codable, Sendable { case wide, abbreviated, condensedAbbreviated, narrow }
            public var option: Option
            public static var wide: Style { .init(option: .wide) }
            public static var abbreviated: Style { .init(option: .abbreviated) }
            public static var condensedAbbreviated: Style { .init(option: .condensedAbbreviated) }
            public static var narrow: Style { .init(option: .narrow) }
        }
        public var fields: Set<Field>
        public var style: Style
        public var locale: Locale
        public init(fields: Set<Field> = [], style: Style = .wide, locale: Locale = .autoupdatingCurrent) {
            self.fields = fields
            self.style = style
            self.locale = locale
        }
    }
}

// MARK: - Date.FormatStyle

extension Date {
    public struct FormatStyle: Hashable, Codable, Sendable {
        public struct DateStyle: Hashable, Codable, Sendable {
            public var rawValue: UInt
            public init(rawValue: UInt) { self.rawValue = rawValue }
            public static let omitted = DateStyle(rawValue: 0)
            public static let numeric = DateStyle(rawValue: 1)
            public static let abbreviated = DateStyle(rawValue: 2)
            public static let long = DateStyle(rawValue: 3)
            public static let complete = DateStyle(rawValue: 4)
        }
        public struct TimeStyle: Hashable, Codable, Sendable {
            public var rawValue: UInt
            public init(rawValue: UInt) { self.rawValue = rawValue }
            public static let omitted = TimeStyle(rawValue: 0)
            public static let shortened = TimeStyle(rawValue: 1)
            public static let standard = TimeStyle(rawValue: 2)
            public static let complete = TimeStyle(rawValue: 3)
        }
        public enum Symbol {
            public struct Era: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Era { .init(on: false) }; public static var abbreviated: Era { .init(on: true) } }
            public struct Quarter: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Quarter { .init(on: false) }; public static var abbreviated: Quarter { .init(on: true) } }
            public struct Year: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Year { .init(on: false) }; public static var defaultDigits: Year { .init(on: true) } }
            public struct Month: Hashable, Codable, Sendable {
                public enum Kind: Int, Hashable, Codable, Sendable { case omitted, digits, wide, abbreviated }
                public var kind: Kind
                public static var omitted: Month { .init(kind: .omitted) }
                public static var wide: Month { .init(kind: .wide) }
                public static var abbreviated: Month { .init(kind: .abbreviated) }
            }
            public struct Week: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Week { .init(on: false) }; public static var defaultDigits: Week { .init(on: true) } }
            public struct Day: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Day { .init(on: false) }; public static var defaultDigits: Day { .init(on: true) } }
            public struct DayOfYear: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: DayOfYear { .init(on: false) }; public static var defaultDigits: DayOfYear { .init(on: true) } }
            public struct Weekday: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Weekday { .init(on: false) }; public static var abbreviated: Weekday { .init(on: true) } }
            public struct Hour: Hashable, Codable, Sendable {
                public enum Kind: Int, Hashable, Codable, Sendable { case omitted, digits, digitsAMPM }
                public var kind: Kind
                public struct AMPMStyle: Hashable, Codable, Sendable {
                    public var rawValue: UInt
                    public init(rawValue: UInt) { self.rawValue = rawValue }
                    public static let omitted = AMPMStyle(rawValue: 0)
                    public static let narrow = AMPMStyle(rawValue: 1)
                    public static let abbreviated = AMPMStyle(rawValue: 2)
                    public static let wide = AMPMStyle(rawValue: 3)
                }
                public static var omitted: Hour { .init(kind: .omitted) }
                public static var defaultDigitsNoAMPM: Hour { .init(kind: .digits) }
                public static func defaultDigits(amPM: AMPMStyle) -> Hour { .init(kind: amPM == .omitted ? .digits : .digitsAMPM) }
            }
            public struct Minute: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Minute { .init(on: false) }; public static var defaultDigits: Minute { .init(on: true) } }
            public struct Second: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: Second { .init(on: false) }; public static var defaultDigits: Second { .init(on: true) } }
            public struct SecondFraction: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: SecondFraction { .init(on: false) } }
            public struct TimeZone: Hashable, Codable, Sendable { public var on: Bool; public static var omitted: TimeZone { .init(on: false) }; public static var abbreviated: TimeZone { .init(on: true) } }
        }

        public var locale: Locale
        public var timeZone: Foundation.TimeZone
        public var calendar: Calendar
        public var capitalizationContext: FormatStyleCapitalizationContext
        var dateStyle: DateStyle?
        var timeStyle: TimeStyle?
        var era: Symbol.Era = .omitted
        var quarter: Symbol.Quarter = .omitted
        var year: Symbol.Year = .omitted
        var month: Symbol.Month = .omitted
        var week: Symbol.Week = .omitted
        var day: Symbol.Day = .omitted
        var dayOfYear: Symbol.DayOfYear = .omitted
        var weekday: Symbol.Weekday = .omitted
        var hour: Symbol.Hour = .omitted
        var minute: Symbol.Minute = .omitted
        var second: Symbol.Second = .omitted
        var secondFraction: Symbol.SecondFraction = .omitted
        var timeZoneSymbol: Symbol.TimeZone = .omitted
        var symbolsSet = false

        public init(date: DateStyle? = nil, time: TimeStyle? = nil, locale: Locale = .autoupdatingCurrent, calendar: Calendar = .autoupdatingCurrent, timeZone: Foundation.TimeZone = .autoupdatingCurrent, capitalizationContext: FormatStyleCapitalizationContext = .unknown) {
            self.locale = locale
            self.calendar = calendar
            self.timeZone = timeZone
            self.capitalizationContext = capitalizationContext
            self.dateStyle = date
            self.timeStyle = time
        }

        public var attributedStyle: Attributed { .init(style: self) }

        public func era(_ format: Symbol.Era = .abbreviated) -> Self { var s = self; s.symbolsSet = true; s.era = format; return s }
        public func quarter(_ format: Symbol.Quarter = .abbreviated) -> Self { var s = self; s.symbolsSet = true; s.quarter = format; return s }
        public func year(_ format: Symbol.Year = .defaultDigits) -> Self { var s = self; s.symbolsSet = true; s.year = format; return s }
        public func month(_ format: Symbol.Month = .abbreviated) -> Self { var s = self; s.symbolsSet = true; s.month = format; return s }
        public func week(_ format: Symbol.Week = .defaultDigits) -> Self { var s = self; s.symbolsSet = true; s.week = format; return s }
        public func day(_ format: Symbol.Day = .defaultDigits) -> Self { var s = self; s.symbolsSet = true; s.day = format; return s }
        public func dayOfYear(_ format: Symbol.DayOfYear = .defaultDigits) -> Self { var s = self; s.symbolsSet = true; s.dayOfYear = format; return s }
        public func weekday(_ format: Symbol.Weekday = .abbreviated) -> Self { var s = self; s.symbolsSet = true; s.weekday = format; return s }
        public func hour(_ format: Symbol.Hour = .defaultDigits(amPM: .abbreviated)) -> Self { var s = self; s.symbolsSet = true; s.hour = format; return s }
        public func minute(_ format: Symbol.Minute = .defaultDigits) -> Self { var s = self; s.symbolsSet = true; s.minute = format; return s }
        public func second(_ format: Symbol.Second = .defaultDigits) -> Self { var s = self; s.symbolsSet = true; s.second = format; return s }
        public func secondFraction(_ format: Symbol.SecondFraction) -> Self { var s = self; s.symbolsSet = true; s.secondFraction = format; return s }
        public func timeZone(_ format: Symbol.TimeZone = .abbreviated) -> Self { var s = self; s.symbolsSet = true; s.timeZoneSymbol = format; return s }

        func render(_ value: Date) -> String {
            var cal = calendar
            cal.timeZone = timeZone
            let c = cal.dateComponents([.year, .month, .day, .hour, .minute, .second, .weekday], from: value)
            if symbolsSet {
                var parts: [String] = []
                if weekday.on, let w = c.weekday { parts.append(_mosWeekday(w, wide: false)) }
                if month.kind != .omitted, let m = c.month {
                    parts.append(month.kind == .wide ? _mosMonth(m, wide: true) : (month.kind == .abbreviated ? _mosMonth(m, wide: false) : String(m)))
                }
                if day.on, let d = c.day { parts.append(String(d)) }
                if year.on, let y = c.year { parts.append(String(y)) }
                var time = ""
                if hour.kind != .omitted, let h = c.hour {
                    let h12 = hour.kind == .digitsAMPM
                    let hourValue = h12 ? (h % 12 == 0 ? 12 : h % 12) : h
                    time = String(hourValue)
                    if minute.on, let mi = c.minute { time += ":" + _mosPad(mi) }
                    if second.on, let s = c.second { time += ":" + _mosPad(s) }
                    if h12 { time += h < 12 ? " AM" : " PM" }
                } else if minute.on, let mi = c.minute {
                    time = _mosPad(mi)
                    if second.on, let s = c.second { time += ":" + _mosPad(s) }
                }
                if !time.isEmpty { parts.append(time) }
                return parts.joined(separator: " ")
            }
            var parts: [String] = []
            if let dateStyle, dateStyle != .omitted {
                let y = c.year ?? 0, m = c.month ?? 1, d = c.day ?? 1
                let id = locale.identifier.lowercased()
                let lang = id.hasPrefix("pt") ? "pt" : id.hasPrefix("de") ? "de" : id.hasPrefix("fr") ? "fr" : "en"
                if dateStyle == .numeric {
                    if lang == "en" { parts.append("\(m)/\(d)/\(y)") }
                    else if lang == "de" { parts.append(String(format: "%02d.%02d.%04d", d, m, y)) }
                    else { parts.append(String(format: "%02d/%02d/%04d", d, m, y)) }
                } else if dateStyle == .abbreviated || dateStyle == .long {
                    let wide = dateStyle == .long
                    let mo = _mosMonth(m, wide: wide, lang: lang)
                    if lang == "pt" { parts.append("\(d) de \(mo) de \(y)") }
                    else if lang == "de" { parts.append("\(d). \(mo) \(y)") }
                    else if lang == "fr" { parts.append("\(d) \(mo) \(y)") }
                    else { parts.append("\(mo) \(d), \(y)") }
                } else if dateStyle == .complete {
                    let wd = _mosWeekday(c.weekday ?? 1, wide: true, lang: lang)
                    let mo = _mosMonth(m, wide: true, lang: lang)
                    if lang == "pt" { parts.append("\(wd), \(d) de \(mo) de \(y)") }
                    else if lang == "de" { parts.append("\(wd), \(d). \(mo) \(y)") }
                    else if lang == "fr" { parts.append("\(wd) \(d) \(mo) \(y)") }
                    else { parts.append("\(wd), \(mo) \(d), \(y)") }
                }
            }
            if let timeStyle, timeStyle != .omitted, let h = c.hour {
                let id = locale.identifier.lowercased()
                let en = !(id.hasPrefix("pt") || id.hasPrefix("de") || id.hasPrefix("fr"))
                if en {
                    let h12 = h % 12 == 0 ? 12 : h % 12
                    var t = "\(h12):\(_mosPad(c.minute ?? 0))"
                    if timeStyle == .standard || timeStyle == .complete { t += ":\(_mosPad(c.second ?? 0))" }
                    t += h < 12 ? " AM" : " PM"
                    parts.append(t)
                } else {
                    var t = String(format: "%02d:%02d", h, c.minute ?? 0)
                    if timeStyle == .standard || timeStyle == .complete { t += String(format: ":%02d", c.second ?? 0) }
                    parts.append(t)
                }
            }
            return parts.joined(separator: ", ")
        }
    }
}

extension Date.FormatStyle: FormatStyle {
    public func format(_ value: Date) -> String { render(value) }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.locale = locale; return copy }
}

extension Date.FormatStyle: DiscreteFormatStyle {
    public func discreteInput(before input: Date) -> Date? { input.addingTimeInterval(-1) }
    public func discreteInput(after input: Date) -> Date? { input.addingTimeInterval(1) }
    public func input(before input: Date) -> Date? { discreteInput(before: input) }
    public func input(after input: Date) -> Date? { discreteInput(after: input) }
}

extension Date.FormatStyle {
    @dynamicMemberLookup
    public struct Attributed: Hashable, Codable, Sendable {
        public var base: Date.FormatStyle
        public init(style: Date.FormatStyle) { self.base = style }
        public subscript<T>(dynamicMember key: KeyPath<Date.FormatStyle, T>) -> T { base[keyPath: key] }
        public subscript<T>(dynamicMember key: WritableKeyPath<Date.FormatStyle, T>) -> T {
            get { base[keyPath: key] }
            set { base[keyPath: key] = newValue }
        }
        public func era(_ format: Date.FormatStyle.Symbol.Era = .abbreviated) -> Self { var s = self; s.base = base.era(format); return s }
        public func quarter(_ format: Date.FormatStyle.Symbol.Quarter = .abbreviated) -> Self { var s = self; s.base = base.quarter(format); return s }
        public func year(_ format: Date.FormatStyle.Symbol.Year = .defaultDigits) -> Self { var s = self; s.base = base.year(format); return s }
        public func month(_ format: Date.FormatStyle.Symbol.Month = .abbreviated) -> Self { var s = self; s.base = base.month(format); return s }
        public func week(_ format: Date.FormatStyle.Symbol.Week = .defaultDigits) -> Self { var s = self; s.base = base.week(format); return s }
        public func day(_ format: Date.FormatStyle.Symbol.Day = .defaultDigits) -> Self { var s = self; s.base = base.day(format); return s }
        public func dayOfYear(_ format: Date.FormatStyle.Symbol.DayOfYear = .defaultDigits) -> Self { var s = self; s.base = base.dayOfYear(format); return s }
        public func weekday(_ format: Date.FormatStyle.Symbol.Weekday = .abbreviated) -> Self { var s = self; s.base = base.weekday(format); return s }
        public func hour(_ format: Date.FormatStyle.Symbol.Hour = .defaultDigits(amPM: .abbreviated)) -> Self { var s = self; s.base = base.hour(format); return s }
        public func minute(_ format: Date.FormatStyle.Symbol.Minute = .defaultDigits) -> Self { var s = self; s.base = base.minute(format); return s }
        public func second(_ format: Date.FormatStyle.Symbol.Second = .defaultDigits) -> Self { var s = self; s.base = base.second(format); return s }
        public func secondFraction(_ format: Date.FormatStyle.Symbol.SecondFraction) -> Self { var s = self; s.base = base.secondFraction(format); return s }
        public func timeZone(_ format: Date.FormatStyle.Symbol.TimeZone = .abbreviated) -> Self { var s = self; s.base = base.timeZone(format); return s }
    }
}

extension Date.FormatStyle.Attributed: FormatStyle {
    public func format(_ value: Date) -> AttributedString { AttributedString(base.render(value)) }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.base = base.locale(locale); return copy }
}

extension Date.FormatStyle.Attributed: DiscreteFormatStyle {
    public func discreteInput(before input: Date) -> Date? { base.discreteInput(before: input) }
    public func discreteInput(after input: Date) -> Date? { base.discreteInput(after: input) }
    public func input(before input: Date) -> Date? { base.input(before: input) }
    public func input(after input: Date) -> Date? { base.input(after: input) }
}

// MARK: - Date.VerbatimFormatStyle

extension Date {
    public struct VerbatimFormatStyle: Hashable, Codable, Sendable {
        public var timeZone: Foundation.TimeZone
        public var calendar: Calendar
        public var locale: Locale?
        var formatPattern: String
        public init(format: String, locale: Locale? = nil, timeZone: Foundation.TimeZone, calendar: Calendar) {
            self.formatPattern = format
            self.locale = locale
            self.timeZone = timeZone
            self.calendar = calendar
        }
        public var attributedStyle: Attributed { .init(base: .init(formatPattern: formatPattern, locale: locale, calendar: calendar, timeZone: timeZone)) }
        public func format(_ value: Date) -> String { Date.FormatStyle(locale: locale ?? .autoupdatingCurrent, calendar: calendar, timeZone: timeZone).render(value) }
        public func locale(_ locale: Locale) -> Self { var copy = self; copy.locale = locale; return copy }
    }
}

extension Date.VerbatimFormatStyle: FormatStyle {}
extension Date.VerbatimFormatStyle: DiscreteFormatStyle {
    public func discreteInput(before input: Date) -> Date? { input.addingTimeInterval(-1) }
    public func discreteInput(after input: Date) -> Date? { input.addingTimeInterval(1) }
    public func input(before input: Date) -> Date? { discreteInput(before: input) }
    public func input(after input: Date) -> Date? { discreteInput(after: input) }
}

extension Date.VerbatimFormatStyle {
    @dynamicMemberLookup
    public struct Attributed: Hashable, Codable, Sendable {
        public struct Base: Hashable, Codable, Sendable {
            public var formatPattern: String
            public var locale: Locale?
            public var calendar: Calendar
            public var timeZone: Foundation.TimeZone
        }
        public var base: Base
        public subscript<T>(dynamicMember key: KeyPath<Base, T>) -> T { base[keyPath: key] }
        public subscript<T>(dynamicMember key: WritableKeyPath<Base, T>) -> T {
            get { base[keyPath: key] }
            set { base[keyPath: key] = newValue }
        }
    }
}

extension Date.VerbatimFormatStyle.Attributed: FormatStyle {
    public func format(_ value: Date) -> AttributedString {
        let style = Date.VerbatimFormatStyle(format: base.formatPattern, locale: base.locale, timeZone: base.timeZone, calendar: base.calendar)
        return AttributedString(style.format(value))
    }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.base.locale = locale; return copy }
}

extension Date.VerbatimFormatStyle.Attributed: DiscreteFormatStyle {
    public func discreteInput(before input: Date) -> Date? { input.addingTimeInterval(-1) }
    public func discreteInput(after input: Date) -> Date? { input.addingTimeInterval(1) }
    public func input(before input: Date) -> Date? { discreteInput(before: input) }
    public func input(after input: Date) -> Date? { discreteInput(after: input) }
}

// MARK: - datas relativas

extension Date {
    public struct RelativeFormatStyle: Hashable, Codable, Sendable {
        public typealias Field = Date.ComponentsFormatStyle.Field
        public struct UnitsStyle: Hashable, Codable, Sendable {
            public enum Option: Int, Hashable, Codable, Sendable { case wide, spellOut, abbreviated, narrow }
            public var option: Option
            public static var wide: UnitsStyle { .init(option: .wide) }
            public static var spellOut: UnitsStyle { .init(option: .spellOut) }
            public static var abbreviated: UnitsStyle { .init(option: .abbreviated) }
            public static var narrow: UnitsStyle { .init(option: .narrow) }
        }
        public struct Presentation: Hashable, Codable, Sendable {
            public enum Option: Int, Hashable, Codable, Sendable { case numeric, named }
            public var option: Option
            public static var numeric: Presentation { .init(option: .numeric) }
            public static var named: Presentation { .init(option: .named) }
        }
        public var presentation: Presentation
        public var unitsStyle: UnitsStyle
        public var capitalizationContext: FormatStyleCapitalizationContext
        public var locale: Locale
        public var calendar: Calendar
        public var allowedFields: Set<Field>
        public init(presentation: Presentation = .numeric, unitsStyle: UnitsStyle = .wide, locale: Locale = .autoupdatingCurrent, calendar: Calendar = .autoupdatingCurrent, capitalizationContext: FormatStyleCapitalizationContext = .unknown) {
            self.presentation = presentation
            self.unitsStyle = unitsStyle
            self.capitalizationContext = capitalizationContext
            self.locale = locale
            self.calendar = calendar
            self.allowedFields = [.year, .month, .week, .day, .hour, .minute, .second]
        }
        public init(allowedFields: Set<Field>, presentation: Presentation = .numeric, unitsStyle: UnitsStyle = .wide, locale: Locale = .autoupdatingCurrent, calendar: Calendar = .autoupdatingCurrent, capitalizationContext: FormatStyleCapitalizationContext = .unknown) {
            self.init(presentation: presentation, unitsStyle: unitsStyle, locale: locale, calendar: calendar, capitalizationContext: capitalizationContext)
            self.allowedFields = allowedFields
        }
    }

    public struct AnchoredRelativeFormatStyle: Hashable, Codable, Sendable {
        public typealias Field = Date.ComponentsFormatStyle.Field
        public typealias Presentation = Date.RelativeFormatStyle.Presentation
        public typealias UnitsStyle = Date.RelativeFormatStyle.UnitsStyle
        public var anchor: Date
        public var presentation: Presentation
        public var unitsStyle: UnitsStyle
        public var capitalizationContext: FormatStyleCapitalizationContext
        public var locale: Locale
        public var calendar: Calendar
        public var allowedFields: Set<Field>
        public init(anchor: Date, presentation: Presentation = .numeric, unitsStyle: UnitsStyle = .wide, locale: Locale = .autoupdatingCurrent, calendar: Calendar = .autoupdatingCurrent, capitalizationContext: FormatStyleCapitalizationContext = .unknown) {
            self.anchor = anchor
            self.presentation = presentation
            self.unitsStyle = unitsStyle
            self.capitalizationContext = capitalizationContext
            self.locale = locale
            self.calendar = calendar
            self.allowedFields = [.year, .month, .week, .day, .hour, .minute, .second]
        }
        public init(anchor: Date, allowedFields: Set<Field>, presentation: Presentation = .numeric, unitsStyle: UnitsStyle = .wide, locale: Locale = .autoupdatingCurrent, calendar: Calendar = .autoupdatingCurrent, capitalizationContext: FormatStyleCapitalizationContext = .unknown) {
            self.init(anchor: anchor, presentation: presentation, unitsStyle: unitsStyle, locale: locale, calendar: calendar, capitalizationContext: capitalizationContext)
            self.allowedFields = allowedFields
        }
    }
}

extension Date.AnchoredRelativeFormatStyle: FormatStyle {
    public func format(_ input: Date) -> String { _mosRelative(anchor.timeIntervalSince(input), fields: allowedFields, style: unitsStyle) }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.locale = locale; return copy }
}
extension Date.AnchoredRelativeFormatStyle: DiscreteFormatStyle {
    public func discreteInput(before input: Date) -> Date? { input.addingTimeInterval(-1) }
    public func discreteInput(after input: Date) -> Date? { input.addingTimeInterval(1) }
    public func input(before input: Date) -> Date? { discreteInput(before: input) }
    public func input(after input: Date) -> Date? { discreteInput(after: input) }
}
extension Date.RelativeFormatStyle: FormatStyle {
    public func format(_ input: Date) -> String { _mosRelative(input.timeIntervalSinceNow, fields: allowedFields, style: unitsStyle) }
    public func locale(_ locale: Locale) -> Self { var copy = self; copy.locale = locale; return copy }
}
extension Date.RelativeFormatStyle: DiscreteFormatStyle {
    public func discreteInput(before input: Date) -> Date? { input.addingTimeInterval(-1) }
    public func discreteInput(after input: Date) -> Date? { input.addingTimeInterval(1) }
    public func input(before input: Date) -> Date? { discreteInput(before: input) }
    public func input(after input: Date) -> Date? { discreteInput(after: input) }
}

// MARK: - Duration

// Duration.UnitsFormatStyle e Duration.TimeFormatStyle vêm do Foundation (userland/sdk/swift-objc/Foundation/
// DurationFormat.swift, com os nomes mangled da Apple); a cópia daqui deixava o tipo ambíguo no OpenSwiftUICore.

// MARK: - texto

private let _mosMonths = ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
private let _mosMonthsShort = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]
private let _mosWeekdays = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"]
private let _mosWeekdaysShort = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"]

private let _mosMonthsPt = ["janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto", "setembro", "outubro", "novembro", "dezembro"]
private let _mosMonthsPtShort = ["jan.", "fev.", "mar.", "abr.", "mai.", "jun.", "jul.", "ago.", "set.", "out.", "nov.", "dez."]
private let _mosWeekdaysPt = ["domingo", "segunda-feira", "terça-feira", "quarta-feira", "quinta-feira", "sexta-feira", "sábado"]
private let _mosMonthsDe = ["Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"]
private let _mosMonthsDeShort = ["Jan.", "Feb.", "März", "Apr.", "Mai", "Juni", "Juli", "Aug.", "Sep.", "Okt.", "Nov.", "Dez."]
private let _mosWeekdaysDe = ["Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"]
private let _mosMonthsFr = ["janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"]
private let _mosMonthsFrShort = ["janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."]
private let _mosWeekdaysFr = ["dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"]

private func _mosMonth(_ m: Int, wide: Bool, lang: String = "en") -> String {
    let names: [String]
    if lang == "pt" { names = wide ? _mosMonthsPt : _mosMonthsPtShort }
    else if lang == "de" { names = wide ? _mosMonthsDe : _mosMonthsDeShort }
    else if lang == "fr" { names = wide ? _mosMonthsFr : _mosMonthsFrShort }
    else { names = wide ? _mosMonths : _mosMonthsShort }
    return names[min(max(m, 1), 12) - 1]
}
private func _mosWeekday(_ w: Int, wide: Bool, lang: String = "en") -> String {
    let names: [String]
    if lang == "pt" { names = _mosWeekdaysPt }
    else if lang == "de" { names = _mosWeekdaysDe }
    else if lang == "fr" { names = _mosWeekdaysFr }
    else { names = wide ? _mosWeekdays : _mosWeekdaysShort }
    return names[min(max(w, 1), 7) - 1]
}
private func _mosGrouped(_ value: Double, frac: Int, trim: Bool, locale: String) -> String {
    let id = locale.lowercased()
    let group: Character = id.hasPrefix("fr") ? " " : id.hasPrefix("en") ? "," : "."
    let dec: Character = id.hasPrefix("en") ? "." : ","
    let neg = value < 0
    var scale = 1.0
    for _ in 0..<frac { scale *= 10 }
    var scaled = (neg ? -value : value) * scale + 0.5
    if scaled < 0 { scaled = 0 }
    var n = UInt64(scaled)
    var div: UInt64 = 1
    for _ in 0..<frac { div *= 10 }
    let ip = frac > 0 ? n / div : n
    var fp = frac > 0 ? n % div : 0
    var digits = String(ip)
    var grouped = ""
    var rest = digits
    while rest.count > 3 {
        grouped = String(group) + String(rest.suffix(3)) + grouped
        rest.removeLast(3)
    }
    digits = rest + grouped
    var text = (neg ? "-" : "") + digits
    if frac > 0 {
        var fracDigits = ""
        var p10 = div / 10
        for _ in 0..<frac {
            let dgt = p10 == 0 ? 0 : Int((fp / p10) % 10)
            fracDigits.append(String(dgt))
            if p10 > 0 { p10 /= 10 }
            _ = fp
        }
        if trim { while fracDigits.last == "0" { fracDigits.removeLast() } }
        if !fracDigits.isEmpty { text.append(dec); text.append(fracDigits) }
    }
    return text
}
private func _mosPad(_ n: Int, _ width: Int = 2) -> String {
    let s = String(n)
    if s.count >= width { return s }
    return String(repeating: "0", count: width - s.count) + s
}
private func _mosRelative(_ seconds: TimeInterval, fields: Set<Date.ComponentsFormatStyle.Field>, style: Date.RelativeFormatStyle.UnitsStyle) -> String {
    let past = seconds < 0
    let absSec = abs(seconds)
    let choices: [(Date.ComponentsFormatStyle.Field, Double, String, String)] = [
        (.year, 31_536_000, "year", "yr"),
        (.month, 2_592_000, "month", "mo"),
        (.week, 604_800, "week", "wk"),
        (.day, 86_400, "day", "day"),
        (.hour, 3_600, "hour", "hr"),
        (.minute, 60, "minute", "min"),
        (.second, 1, "second", "sec"),
    ]
    for (field, size, name, short) in choices where fields.contains(field) && absSec >= size {
        let n = Int(absSec / size)
        let unit = style == .narrow || style == .abbreviated ? short : name
        let body = "\(n) \(unit)" + (n == 1 || style == .narrow ? "" : (style == .abbreviated ? "" : "s"))
        if past { return body + " ago" }
        return "in " + body
    }
    return past ? "just now" : "now"
}

#endif // !MOS_FI
