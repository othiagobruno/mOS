// mOS — overlay Foundation: Duration.UnitsFormatStyle e Duration.TimeFormatStyle ("1 hr, 2 min, 5 sec", "1:02:05"),
// que no macOS vêm do FoundationInternationalization e o swift-foundation deste build não traz. Assinaturas do
// .swiftinterface do SDK; o corpo é do mOS: a decomposição em unidades e o arredondamento em Swift, os textos pela
// ICU do libSystem (fdn_skeleton_format/fdn_list_format em fdn_fmt_core.c), com os dados do CLDR como no macOS.
// Fora: o Attributed devolve o texto sem os atributos de campo (durationField), e o DiscreteFormatStyle dá as fronteiras
// do menor passo mostrado (não as do texto exato quando a maior unidade some ou aparece).
#if !MOS_FI   // com o FoundationInternationalization (MOS_FI) estes estilos vêm de lá, sobre a ICU

// MARK: - NumberFormatStyleConfiguration.Grouping (o resto do NumberFormatStyleConfiguration não está aqui)

public enum NumberFormatStyleConfiguration {
    public typealias RoundingRule = FloatingPointRoundingRule

    public struct Grouping: Codable, Hashable, CustomStringConvertible, Sendable {
        internal var _never: Bool
        public static var automatic: Grouping { Grouping(_never: false) }
        public static var never: Grouping { Grouping(_never: true) }
        public var description: String { _never ? "never" : "automatic" }
    }
}

// MARK: - UnitsFormatStyle

extension Duration {
    public struct UnitsFormatStyle: FormatStyle, Sendable {
        public struct UnitWidth: Codable, Hashable, Sendable {
            internal var _raw: Int   // 0 largo, 1 abreviado, 2 abreviado condensado, 3 estreito
            public static var wide: UnitWidth { UnitWidth(_raw: 0) }
            public static var abbreviated: UnitWidth { UnitWidth(_raw: 1) }
            public static var condensedAbbreviated: UnitWidth { UnitWidth(_raw: 2) }
            public static var narrow: UnitWidth { UnitWidth(_raw: 3) }
        }

        public struct Unit: Codable, Hashable, Sendable {
            internal var _raw: Int   // índice em _MOSDurFmt.units (semanas ... nanossegundos)
            public static var weeks: Unit { Unit(_raw: 0) }
            public static var days: Unit { Unit(_raw: 1) }
            public static var hours: Unit { Unit(_raw: 2) }
            public static var minutes: Unit { Unit(_raw: 3) }
            public static var seconds: Unit { Unit(_raw: 4) }
            public static var milliseconds: Unit { Unit(_raw: 5) }
            public static var microseconds: Unit { Unit(_raw: 6) }
            public static var nanoseconds: Unit { Unit(_raw: 7) }
        }

        public struct ZeroValueUnitsDisplayStrategy: Codable, Hashable, Sendable {
            internal var _length: Int   // 0 = esconde
            public static var hide: ZeroValueUnitsDisplayStrategy { ZeroValueUnitsDisplayStrategy(_length: 0) }
            public static func show(length: Int) -> ZeroValueUnitsDisplayStrategy {
                ZeroValueUnitsDisplayStrategy(_length: max(length, 1))
            }
        }

        public struct FractionalPartDisplayStrategy: Codable, Hashable, Sendable {
            public var minimumLength: Int
            public var maximumLength: Int
            public var roundingRule: FloatingPointRoundingRule
            public var roundingIncrement: Double?

            public init<Range: RangeExpression>(lengthLimits: Range, roundingRule: FloatingPointRoundingRule = .toNearestOrEven,
                                                roundingIncrement: Double? = nil) where Range.Bound == Int {
                let r = lengthLimits.relative(to: 0..<Int.max)
                minimumLength = r.lowerBound
                maximumLength = max(r.upperBound - 1, r.lowerBound)
                self.roundingRule = roundingRule
                self.roundingIncrement = roundingIncrement
            }

            public static func show(length: Int, rounded rule: FloatingPointRoundingRule = .toNearestOrEven,
                                    increment: Double? = nil) -> FractionalPartDisplayStrategy {
                FractionalPartDisplayStrategy(lengthLimits: length...length, roundingRule: rule, roundingIncrement: increment)
            }

            public static var hide: FractionalPartDisplayStrategy { .hide(rounded: .toNearestOrEven) }

            public static func hide(rounded: FloatingPointRoundingRule = .toNearestOrEven) -> FractionalPartDisplayStrategy {
                FractionalPartDisplayStrategy(lengthLimits: 0...0, roundingRule: rounded)
            }

            private enum CodingKeys: String, CodingKey { case minimumLength, maximumLength, roundingRule, roundingIncrement }

            public init(from decoder: any Decoder) throws {
                let c = try decoder.container(keyedBy: CodingKeys.self)
                minimumLength = try c.decode(Int.self, forKey: .minimumLength)
                maximumLength = try c.decode(Int.self, forKey: .maximumLength)
                roundingRule = _MOSDurFmt.rule(try c.decode(Int.self, forKey: .roundingRule))
                roundingIncrement = try c.decodeIfPresent(Double.self, forKey: .roundingIncrement)
            }

            public func encode(to encoder: any Encoder) throws {
                var c = encoder.container(keyedBy: CodingKeys.self)
                try c.encode(minimumLength, forKey: .minimumLength)
                try c.encode(maximumLength, forKey: .maximumLength)
                try c.encode(_MOSDurFmt.ruleCode(roundingRule), forKey: .roundingRule)
                try c.encodeIfPresent(roundingIncrement, forKey: .roundingIncrement)
            }
        }

        public var locale: Locale
        public var allowedUnits: Set<Unit>
        public var unitWidth: UnitWidth
        public var maximumUnitCount: Int?
        public var zeroValueUnitsDisplay: ZeroValueUnitsDisplayStrategy
        public var fractionalPartDisplay: FractionalPartDisplayStrategy
        public var valueLengthLimits: Range<Int>?

        public init(allowedUnits: Set<Unit>, width: UnitWidth, maximumUnitCount: Int? = nil,
                    zeroValueUnits: ZeroValueUnitsDisplayStrategy = .hide, valueLength: Int? = nil,
                    fractionalPart: FractionalPartDisplayStrategy = .hide) {
            self.locale = .autoupdatingCurrent
            self.allowedUnits = allowedUnits
            self.unitWidth = width
            self.maximumUnitCount = maximumUnitCount
            self.zeroValueUnitsDisplay = zeroValueUnits
            self.valueLengthLimits = valueLength.map { $0..<($0 + 1) }
            self.fractionalPartDisplay = fractionalPart
        }

        public init<ValueRange: RangeExpression>(allowedUnits: Set<Unit>, width: UnitWidth, maximumUnitCount: Int? = nil,
                                                 zeroValueUnits: ZeroValueUnitsDisplayStrategy = .hide,
                                                 valueLengthLimits: ValueRange,
                                                 fractionalPart: FractionalPartDisplayStrategy = .hide)
            where ValueRange.Bound == Int {
            self.init(allowedUnits: allowedUnits, width: width, maximumUnitCount: maximumUnitCount,
                      zeroValueUnits: zeroValueUnits, valueLength: nil, fractionalPart: fractionalPart)
            self.valueLengthLimits = valueLengthLimits.relative(to: 0..<Int.max)
        }

        public func format(_ duration: Duration) -> String {
            let (s, a) = duration.components
            return _MOSDurFmt.units(seconds: s, attoseconds: a, locale: locale.identifier,
                                    allowed: allowedUnits.map { $0._raw }, width: unitWidth._raw,
                                    maxCount: maximumUnitCount, zeroLength: zeroValueUnitsDisplay._length,
                                    minValueLength: valueLengthLimits?.lowerBound ?? 1,
                                    fracMin: fractionalPartDisplay.minimumLength, fracMax: fractionalPartDisplay.maximumLength,
                                    rule: fractionalPartDisplay.roundingRule,
                                    increment: fractionalPartDisplay.roundingIncrement)
        }

        public func locale(_ locale: Locale) -> UnitsFormatStyle {
            var c = self
            c.locale = locale
            return c
        }

        public var attributed: Attributed { Attributed(innerStyle: self) }

        @dynamicMemberLookup
        public struct Attributed: FormatStyle, Sendable {
            internal var innerStyle: UnitsFormatStyle

            public func format(_ duration: Duration) -> AttributedString { AttributedString(innerStyle.format(duration)) }

            public func locale(_ locale: Locale) -> Attributed { Attributed(innerStyle: innerStyle.locale(locale)) }

            public subscript<T>(dynamicMember key: KeyPath<UnitsFormatStyle, T>) -> T { innerStyle[keyPath: key] }

            public subscript<T>(dynamicMember key: WritableKeyPath<UnitsFormatStyle, T>) -> T {
                get { innerStyle[keyPath: key] }
                set { innerStyle[keyPath: key] = newValue }
            }
        }
    }
}

extension FormatStyle where Self == Duration.UnitsFormatStyle {
    public static func units(allowed units: Set<Duration.UnitsFormatStyle.Unit> = [.hours, .minutes, .seconds],
                             width: Duration.UnitsFormatStyle.UnitWidth = .abbreviated, maximumUnitCount: Int? = nil,
                             zeroValueUnits: Duration.UnitsFormatStyle.ZeroValueUnitsDisplayStrategy = .hide,
                             valueLength: Int? = nil,
                             fractionalPart: Duration.UnitsFormatStyle.FractionalPartDisplayStrategy = .hide) -> Self {
        Duration.UnitsFormatStyle(allowedUnits: units, width: width, maximumUnitCount: maximumUnitCount,
                                  zeroValueUnits: zeroValueUnits, valueLength: valueLength, fractionalPart: fractionalPart)
    }

    public static func units<ValueRange: RangeExpression>(
        allowed units: Set<Duration.UnitsFormatStyle.Unit> = [.hours, .minutes, .seconds],
        width: Duration.UnitsFormatStyle.UnitWidth = .abbreviated, maximumUnitCount: Int? = nil,
        zeroValueUnits: Duration.UnitsFormatStyle.ZeroValueUnitsDisplayStrategy = .hide, valueLengthLimits: ValueRange,
        fractionalPart: Duration.UnitsFormatStyle.FractionalPartDisplayStrategy = .hide
    ) -> Self where ValueRange.Bound == Int {
        Duration.UnitsFormatStyle(allowedUnits: units, width: width, maximumUnitCount: maximumUnitCount,
                                  zeroValueUnits: zeroValueUnits, valueLengthLimits: valueLengthLimits,
                                  fractionalPart: fractionalPart)
    }
}

// MARK: - TimeFormatStyle

extension Duration {
    public struct TimeFormatStyle: FormatStyle, Sendable {
        public struct Pattern: Hashable, Codable, Sendable {
            internal var _kind: Int          // 0 hora:minuto, 1 hora:minuto:segundo, 2 minuto:segundo
            internal var _pad: Int           // dígitos mínimos do primeiro campo
            internal var _fraction: Int      // casas dos segundos
            internal var _rounding: FloatingPointRoundingRule

            public static var hourMinute: Pattern { .hourMinute(padHourToLength: 1) }

            public static func hourMinute(padHourToLength: Int, roundSeconds: FloatingPointRoundingRule = .toNearestOrEven)
                -> Pattern {
                Pattern(_kind: 0, _pad: padHourToLength, _fraction: 0, _rounding: roundSeconds)
            }

            public static var hourMinuteSecond: Pattern { .hourMinuteSecond(padHourToLength: 1) }

            public static func hourMinuteSecond(padHourToLength: Int, fractionalSecondsLength: Int = 0,
                                                roundFractionalSeconds: FloatingPointRoundingRule = .toNearestOrEven)
                -> Pattern {
                Pattern(_kind: 1, _pad: padHourToLength, _fraction: fractionalSecondsLength, _rounding: roundFractionalSeconds)
            }

            public static var minuteSecond: Pattern { .minuteSecond(padMinuteToLength: 1) }

            public static func minuteSecond(padMinuteToLength: Int, fractionalSecondsLength: Int = 0,
                                            roundFractionalSeconds: FloatingPointRoundingRule = .toNearestOrEven)
                -> Pattern {
                Pattern(_kind: 2, _pad: padMinuteToLength, _fraction: fractionalSecondsLength,
                        _rounding: roundFractionalSeconds)
            }

            private enum CodingKeys: String, CodingKey { case kind, pad, fraction, rounding }

            internal init(_kind: Int, _pad: Int, _fraction: Int, _rounding: FloatingPointRoundingRule) {
                self._kind = _kind; self._pad = _pad; self._fraction = _fraction; self._rounding = _rounding
            }

            public init(from decoder: any Decoder) throws {
                let c = try decoder.container(keyedBy: CodingKeys.self)
                _kind = try c.decode(Int.self, forKey: .kind)
                _pad = try c.decode(Int.self, forKey: .pad)
                _fraction = try c.decode(Int.self, forKey: .fraction)
                _rounding = _MOSDurFmt.rule(try c.decode(Int.self, forKey: .rounding))
            }

            public func encode(to encoder: any Encoder) throws {
                var c = encoder.container(keyedBy: CodingKeys.self)
                try c.encode(_kind, forKey: .kind)
                try c.encode(_pad, forKey: .pad)
                try c.encode(_fraction, forKey: .fraction)
                try c.encode(_MOSDurFmt.ruleCode(_rounding), forKey: .rounding)
            }
        }

        public var locale: Locale
        public var pattern: Pattern
        internal var _grouping: NumberFormatStyleConfiguration.Grouping = .automatic

        public var attributed: Attributed { Attributed(innerStyle: self) }

        public init(pattern: Pattern, locale: Locale = .autoupdatingCurrent) {
            self.pattern = pattern
            self.locale = locale
        }

        public func format(_ value: Duration) -> String {
            let (s, a) = value.components
            return _MOSDurFmt.time(seconds: s, attoseconds: a, locale: locale.identifier, kind: pattern._kind,
                                   pad: pattern._pad, fraction: pattern._fraction, rule: pattern._rounding,
                                   grouping: _grouping != .never)
        }

        public func locale(_ locale: Locale) -> TimeFormatStyle {
            var c = self
            c.locale = locale
            return c
        }

        @dynamicMemberLookup
        public struct Attributed: FormatStyle, Sendable {
            internal var innerStyle: TimeFormatStyle

            public func locale(_ locale: Locale) -> Attributed { Attributed(innerStyle: innerStyle.locale(locale)) }

            public func format(_ value: Duration) -> AttributedString { AttributedString(innerStyle.format(value)) }

            public subscript<T>(dynamicMember key: KeyPath<TimeFormatStyle, T>) -> T { innerStyle[keyPath: key] }

            public subscript<T>(dynamicMember key: WritableKeyPath<TimeFormatStyle, T>) -> T {
                get { innerStyle[keyPath: key] }
                set { innerStyle[keyPath: key] = newValue }
            }

            public func grouping(_ grouping: NumberFormatStyleConfiguration.Grouping) -> Attributed {
                Attributed(innerStyle: innerStyle.grouping(grouping))
            }
        }
    }
}

extension Duration.TimeFormatStyle {
    public func grouping(_ grouping: NumberFormatStyleConfiguration.Grouping) -> Duration.TimeFormatStyle {
        var c = self
        c._grouping = grouping
        return c
    }

    public var grouping: NumberFormatStyleConfiguration.Grouping {
        get { _grouping }
        set { _grouping = newValue }
    }
}

extension FormatStyle where Self == Duration.TimeFormatStyle {
    public static func time(pattern: Duration.TimeFormatStyle.Pattern) -> Self {
        Duration.TimeFormatStyle(pattern: pattern)
    }
}

extension Duration {
    public func formatted<S: FormatStyle>(_ v: S) -> S.FormatOutput where S.FormatInput == Duration { v.format(self) }

    /// "1:02:05", como o macOS
    public func formatted() -> String { TimeFormatStyle(pattern: .hourMinuteSecond).format(self) }
}

// MARK: - DiscreteFormatStyle: o texto muda nos múltiplos do menor passo mostrado (meio passo nas regras "ao mais próximo")

extension Duration.UnitsFormatStyle: DiscreteFormatStyle {
    internal var _step: (Double, FloatingPointRoundingRule) {
        let menor = allowedUnits.map { $0._raw }.filter { $0 >= 0 && $0 < _MOSDurFmt.units.count }.max() ?? 4
        var u = _MOSDurFmt.units[menor].1
        if let inc = fractionalPartDisplay.roundingIncrement, inc > 0 { u *= inc }
        else { for _ in 0..<max(fractionalPartDisplay.maximumLength, 0) { u /= 10 } }
        return (u, fractionalPartDisplay.roundingRule)
    }

    public func discreteInput(before input: Duration) -> Duration? { _MOSDurFmt.before(input, _step) }
    public func discreteInput(after input: Duration) -> Duration? { _MOSDurFmt.after(input, _step) }
}

extension Duration.UnitsFormatStyle.Attributed: DiscreteFormatStyle {
    public func discreteInput(before input: Duration) -> Duration? { innerStyle.discreteInput(before: input) }
    public func discreteInput(after input: Duration) -> Duration? { innerStyle.discreteInput(after: input) }
}

extension Duration.TimeFormatStyle: DiscreteFormatStyle {
    internal var _step: (Double, FloatingPointRoundingRule) {
        if pattern._kind == 0 { return (60, pattern._rounding) }
        var u = 1.0
        for _ in 0..<max(pattern._fraction, 0) { u /= 10 }
        return (u, pattern._rounding)
    }

    public func discreteInput(before input: Duration) -> Duration? { _MOSDurFmt.before(input, _step) }
    public func discreteInput(after input: Duration) -> Duration? { _MOSDurFmt.after(input, _step) }
}

extension Duration.TimeFormatStyle.Attributed: DiscreteFormatStyle {
    public func discreteInput(before input: Duration) -> Duration? { innerStyle.discreteInput(before: input) }
    public func discreteInput(after input: Duration) -> Duration? { innerStyle.discreteInput(after: input) }
}

// MARK: - núcleo (só stdlib + fdn_skeleton_format/fdn_list_format; tools/duration_hosttest.sh compila daqui em diante)

internal enum _MOSDurFmt {
    /// nome ICU e tamanho em segundos de cada unidade, da maior para a menor
    static let units: [(String, Double)] = [
        ("duration-week", 604_800), ("duration-day", 86_400), ("duration-hour", 3_600), ("duration-minute", 60),
        ("duration-second", 1), ("duration-millisecond", 1e-3), ("duration-microsecond", 1e-6),
        ("duration-nanosecond", 1e-9),
    ]
    /// razão inteira entre unidades vizinhas (semana/dia = 7 ... micro/nano = 1000)
    static let step: [Int64] = [7, 24, 60, 60, 1000, 1000, 1000]

    static func rule(_ k: Int) -> FloatingPointRoundingRule {
        switch k {
        case 0: return .toNearestOrAwayFromZero
        case 2: return .up
        case 3: return .down
        case 4: return .towardZero
        case 5: return .awayFromZero
        default: return .toNearestOrEven
        }
    }

    static func ruleCode(_ r: FloatingPointRoundingRule) -> Int {
        switch r {
        case .toNearestOrAwayFromZero: return 0
        case .up: return 2
        case .down: return 3
        case .towardZero: return 4
        case .awayFromZero: return 5
        default: return 1
        }
    }

    static func skeleton(_ loc: String, _ sk: String, _ v: Double) -> String {
        var buf = [CChar](repeating: 0, count: 256)
        let n = fdn_skeleton_format(loc, sk, v, &buf, Int32(buf.count))
        if n <= 0 { return v == v.rounded() ? String(Int64(v)) : String(v) }
        return String(decoding: buf.prefix(Int(min(n, 255))).map { UInt8(bitPattern: $0) }, as: UTF8.self)
    }

    static func list(_ loc: String, _ width: Int32, _ items: [String]) -> String {
        if items.count <= 1 { return items.first ?? "" }
        var cstrs = items.map { strdup($0) }
        defer { cstrs.forEach { free($0) } }
        var buf = [CChar](repeating: 0, count: 1024)
        let n = cstrs.withUnsafeMutableBufferPointer { p -> Int32 in
            p.baseAddress!.withMemoryRebound(to: UnsafePointer<CChar>?.self, capacity: p.count) {
                fdn_list_format(loc, 2, width, $0, Int32(items.count), &buf, Int32(buf.count))
            }
        }
        if n <= 0 { return items.joined(separator: ", ") }
        return String(decoding: buf.prefix(Int(min(n, 1023))).map { UInt8(bitPattern: $0) }, as: UTF8.self)
    }

    /// fronteiras em k·u (+ u/2 nas regras ao mais próximo); antes = 1 attossegundo antes da última fronteira ≤ x,
    /// depois = a primeira fronteira > x
    static func offset(_ s: (Double, FloatingPointRoundingRule)) -> Double {
        switch s.1 {
        case .toNearestOrEven, .toNearestOrAwayFromZero: return s.0 / 2
        default: return 0
        }
    }

    static func before(_ d: Duration, _ s: (Double, FloatingPointRoundingRule)) -> Duration? {
        let (sec, atto) = d.components
        let x = Double(sec) + Double(atto) * 1e-18, off = offset(s)
        guard s.0 > 0, x.isFinite else { return nil }
        let b = ((x - off) / s.0).rounded(.down) * s.0 + off
        return Duration.seconds(b) - Duration(secondsComponent: 0, attosecondsComponent: 1)
    }

    static func after(_ d: Duration, _ s: (Double, FloatingPointRoundingRule)) -> Duration? {
        let (sec, atto) = d.components
        let x = Double(sec) + Double(atto) * 1e-18, off = offset(s)
        guard s.0 > 0, x.isFinite else { return nil }
        return Duration.seconds((((x - off) / s.0).rounded(.down) + 1) * s.0 + off)
    }

    static func intWidth(_ n: Int) -> String { "integer-width/*" + String(repeating: "0", count: max(n, 1)) }

    /// arredonda `x` a `digits` casas pela regra (e, se houver, ao múltiplo de `increment`)
    static func round(_ x: Double, _ digits: Int, _ rule: FloatingPointRoundingRule, _ increment: Double?) -> Double {
        if let inc = increment, inc > 0 { return (x / inc).rounded(rule) * inc }
        var p = 1.0
        for _ in 0..<max(digits, 0) { p *= 10 }
        return (x * p).rounded(rule) / p
    }

    static func units(seconds: Int64, attoseconds: Int64, locale: String, allowed: [Int], width: Int, maxCount: Int?,
                      zeroLength: Int, minValueLength: Int, fracMin: Int, fracMax: Int,
                      rule: FloatingPointRoundingRule, increment: Double?) -> String {
        let total = Double(seconds) + Double(attoseconds) * 1e-18
        let negative = total < 0
        let t = abs(total)
        var idx = Array(Set(allowed.filter { $0 >= 0 && $0 < units.count })).sorted()
        if idx.isEmpty { idx = [2, 3, 4] }

        // com limite de unidades: a partir da maior unidade que não dá zero
        var used = idx
        if let m = maxCount, m > 0 {
            let first = idx.firstIndex { t / units[$0].1 >= 1 } ?? (idx.count - 1)
            used = Array(idx[first..<min(first + m, idx.count)])
        }
        let last = used[used.count - 1]
        let q = round(t / units[last].1, fracMax, rule, increment)
        var whole = Int64(q.rounded(.down))
        let frac = q - Double(whole)

        // decompõe o inteiro da menor unidade nas maiores (razões inteiras entre unidades vizinhas)
        var values = [Double](repeating: 0, count: used.count)
        for k in stride(from: used.count - 1, to: 0, by: -1) {
            var r: Int64 = 1
            for s in used[k - 1]..<used[k] { r *= step[s] }
            values[k] = Double(whole % r)
            whole /= r
        }
        values[0] = Double(whole)
        values[used.count - 1] += frac

        var shown: [(Int, Double, Bool)] = []   // unidade, valor, é a última
        for (k, u) in used.enumerated() where zeroLength > 0 || values[k] != 0 {
            shown.append((u, values[k], k == used.count - 1))
        }
        if shown.isEmpty { shown = [(last, 0, true)] }

        let w: String
        switch width {
        case 0: w = "unit-width-full-name"
        case 3: w = "unit-width-narrow"
        default: w = "unit-width-short"
        }
        let minInt = max(minValueLength, zeroLength, 1)
        var items: [String] = []
        for (n, (u, v, isLast)) in shown.enumerated() {
            var sk = "measure-unit/\(units[u].0) \(w) \(intWidth(minInt))"
            if isLast && fracMax > 0 {
                sk += " ." + String(repeating: "0", count: fracMin) + String(repeating: "#", count: max(fracMax - fracMin, 0))
            } else {
                sk += " precision-integer"
            }
            items.append(skeleton(locale, sk, negative && n == 0 ? -v : v))
        }
        // largo e abreviado vão pela lista de unidades do CLDR ("1 h, 2 min e 5 seg"); condensado e estreito, espaço
        switch width {
        case 0: return list(locale, 0, items)
        case 1: return list(locale, 1, items)
        default: return items.joined(separator: " ")
        }
    }

    static func time(seconds: Int64, attoseconds: Int64, locale: String, kind: Int, pad: Int, fraction: Int,
                     rule: FloatingPointRoundingRule, grouping: Bool) -> String {
        let total = Double(seconds) + Double(attoseconds) * 1e-18
        let negative = total < 0
        let t = abs(total)
        let g = grouping ? "" : " group-off"
        var parts: [String] = []
        if kind == 0 {
            let q = Int64((t / 60).rounded(rule))
            parts.append(skeleton(locale, intWidth(pad) + " precision-integer" + g, Double(q / 60)))
            parts.append(skeleton(locale, intWidth(2) + " precision-integer group-off", Double(q % 60)))
        } else {
            let q = round(t, fraction, rule, nil)
            let whole = Int64(q.rounded(.down))
            let sec = Double(whole % 60) + (q - Double(whole))
            let secSk = intWidth(2) + (fraction > 0 ? " ." + String(repeating: "0", count: fraction) : " precision-integer")
                + " group-off"
            if kind == 1 {
                parts.append(skeleton(locale, intWidth(pad) + " precision-integer" + g, Double(whole / 3600)))
                parts.append(skeleton(locale, intWidth(2) + " precision-integer group-off", Double(whole / 60 % 60)))
            } else {
                parts.append(skeleton(locale, intWidth(pad) + " precision-integer" + g, Double(whole / 60)))
            }
            parts.append(skeleton(locale, secSk, sec))
        }
        return (negative && t > 0 ? "-" : "") + parts.joined(separator: ":")
    }
}
#endif
