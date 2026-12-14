// mOS — overlay Foundation: Date.ComponentsFormatStyle completo ("2 hours, 30 minutes" de um Range<Date>), no lugar do
// stub do swift-foundation aberto (Date+ComponentsFormatStyle+Stub.swift, que só traz o Field). Assinaturas do
// .swiftinterface do SDK; o corpo é do mOS, sobre o FoundationInternationalization:
//  - os componentes saem do Calendar (dateComponents(_:from:to:)) do início ao fim da faixa;
//  - cada campo é formatado pelo ICUMeasurementNumberFormatter (unidade duration-* do CLDR, largura do estilo) e a lista
//    pelo padrão de lista de unidades de tempo (uatmufmt_getListPattern), como no Duration.UnitsFormatStyle;
//  - spellOut escreve o número por extenso (unum UNUM_SPELLOUT) com o nome inteiro da unidade.
// O Field mantém a forma interna do stub (Option, component, init(component:)), que o RelativeFormatStyle do FI usa.
// Escolhas que o SDK não documenta: com fields nil entram todos os campos; os campos zerados somem, e uma faixa vazia
// mostra o menor campo com 0; no DiscreteFormatStyle o início da faixa fica fixo e o fim anda (tempo decorrido). O
// isPositive (true por padrão, como no macOS) é guardado e entra na igualdade, mas não muda o texto. O timeDuration é
// posicional ("1:02:05", pelo Duration.TimeFormatStyle) e o condensedAbbreviated tira o espaço entre número e unidade.
#if MOS_FI

#if canImport(FoundationEssentials)
import FoundationEssentials
#endif
internal import _FoundationICU

extension Date {

    @available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
    public struct ComponentsFormatStyle : Foundation.FormatStyle, Codable, Hashable, Sendable {

        public struct Field : Codable, Hashable, Sendable {
            enum Option : Int, Codable, Hashable, CaseIterable, Comparable {
                case year
                case month
                case week
                case day
                case hour
                case minute
                case second

                var component: Calendar.Component {
                    switch self {
                    case .year: return .year
                    case .month: return .month
                    case .week: return .weekOfMonth
                    case .day: return .day
                    case .hour: return .hour
                    case .minute: return .minute
                    case .second: return .second
                    }
                }

                init?(component: Calendar.Component) {
                    switch component {
                    case .year: self = .year
                    case .month: self = .month
                    case .weekOfYear, .weekOfMonth: self = .week
                    case .day: self = .day
                    case .hour: self = .hour
                    case .minute: self = .minute
                    case .second: self = .second
                    default: return nil
                    }
                }

                /// maior unidade primeiro: .year > .second
                static func < (lhs: Self, rhs: Self) -> Bool { lhs.rawValue > rhs.rawValue }

                /// unidade do CLDR para o ICU
                var _mosUnidade: String {
                    switch self {
                    case .year: return "year"
                    case .month: return "month"
                    case .week: return "week"
                    case .day: return "day"
                    case .hour: return "hour"
                    case .minute: return "minute"
                    case .second: return "second"
                    }
                }
            }

            var option: Option

            public static var year: Field { .init(option: .year) }
            public static var month: Field { .init(option: .month) }
            public static var week: Field { .init(option: .week) }
            public static var day: Field { .init(option: .day) }
            public static var hour: Field { .init(option: .hour) }
            public static var minute: Field { .init(option: .minute) }
            public static var second: Field { .init(option: .second) }
        }

        public struct Style : Codable, Hashable, Sendable {
            enum Option : Int, Codable, Hashable {
                case wide
                case abbreviated
                case condensedAbbreviated
                case narrow
                case spellOut
            }
            var option: Option

            public static var wide: Style { .init(option: .wide) }
            public static var abbreviated: Style { .init(option: .abbreviated) }
            public static var condensedAbbreviated: Style { .init(option: .condensedAbbreviated) }
            public static var narrow: Style { .init(option: .narrow) }
            public static var spellOut: Style { .init(option: .spellOut) }

            /// largura da unidade no ICU e o padrão de lista (o condensado usa a abreviada com a lista mais curta)
            var _mosLarguraLista: Duration.UnitsFormatStyle.UnitWidth {
                switch option {
                case .wide, .spellOut: return .wide
                case .abbreviated: return .abbreviated
                case .condensedAbbreviated: return .condensedAbbreviated
                case .narrow: return .narrow
                }
            }
        }

        public var style: Style
        public var fields: Set<Field>?
        public var calendar: Calendar
        public var locale: Locale
        @available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
        public var isPositive: Bool {
            get { _isPositive }
            set { _isPositive = newValue }
        }
        var _isPositive: Bool = true
        /// o timeDuration: "1:02:05" (horas, minutos e segundos na posição), no lugar da lista de unidades
        var _mosPosicional: Bool = false

        public init(style: Style, locale: Locale = .autoupdatingCurrent, calendar: Calendar = .autoupdatingCurrent, fields: Set<Field>? = nil) {
            self.style = style
            self.locale = locale
            self.calendar = calendar
            self.fields = fields
        }

        public func calendar(_ calendar: Calendar) -> Self {
            var s = self
            s.calendar = calendar
            return s
        }

        public func locale(_ locale: Locale) -> Self {
            var s = self
            s.locale = locale
            return s
        }

        // MARK: formatação

        /// campos pedidos, do maior para o menor
        var _mosCampos: [Field.Option] {
            let pedidos = fields.map { Set($0.map(\.option)) } ?? Set(Field.Option.allCases)
            return Field.Option.allCases.filter { pedidos.contains($0) }
        }

        /// componente do Calendar de cada campo: a semana é a do mês quando o mês também entra, senão a do ano
        func _mosComponente(_ o: Field.Option, em campos: [Field.Option]) -> Calendar.Component {
            if o == .week { return campos.contains(.month) ? .weekOfMonth : .weekOfYear }
            return o.component
        }

        /// valores de cada campo pedido entre o início e o fim da faixa
        func _mosValores(_ v: Range<Date>) -> [(Field.Option, Int)] {
            let campos = _mosCampos
            guard !campos.isEmpty else { return [] }
            let comps = Set(campos.map { _mosComponente($0, em: campos) })
            let dc = calendar.dateComponents(comps, from: v.lowerBound, to: v.upperBound)
            return campos.map { ($0, abs(dc.value(for: _mosComponente($0, em: campos)) ?? 0)) }
        }

        func _mosCampoFormatado(_ o: Field.Option, _ n: Int) -> String {
            let largura: ICUMeasurementNumberFormatter.UnitWidth
            switch style.option {
            case .wide, .spellOut: largura = .wide
            case .abbreviated, .condensedAbbreviated: largura = .abbreviated
            case .narrow: largura = .narrow
            }
            let skeleton = ICUMeasurementNumberFormatter.skeleton("measure-unit/duration-\(o._mosUnidade)", width: largura, usage: nil, numberFormatStyle: nil)
            var texto = ICUMeasurementNumberFormatter.create(for: skeleton, locale: locale)?.format(Double(n)) ?? "\(n) \(o._mosUnidade)"
            if style.option == .condensedAbbreviated {
                // o CLDR não tem a forma condensada: a abreviada sem o espaço comum entre o número e a unidade ("2hr");
                // os espaços sem quebra ficam, como no macOS ("2\u{202f}h" em fr_FR)
                texto.removeAll { $0 == " " }
            }
            guard style.option == .spellOut, let extenso = _mosPorExtenso(n) else { return texto }
            // o número formatado em algarismos dá lugar ao extenso; a unidade (no plural certo para n) fica
            let algarismos = ICUMeasurementNumberFormatter.create(for: "", locale: locale)?.format(Double(n)) ?? String(n)
            guard let r = texto.range(of: algarismos) else { return texto }
            return texto.replacingCharacters(in: r, with: extenso)
        }

        func _mosPorExtenso(_ n: Int) -> String? {
            var status = U_ZERO_ERROR
            guard let nf = unum_open(UNUM_SPELLOUT, nil, 0, locale.identifier, nil, &status), status.isSuccess else { return nil }
            defer { unum_close(nf) }
            var buf = [UChar](repeating: 0, count: 256)
            status = U_ZERO_ERROR
            let len = unum_formatInt64(nf, Int64(n), &buf, Int32(buf.count), nil, &status)
            guard status.isSuccess, len > 0 else { return nil }
            return String(decoding: buf[0 ..< Int(len)], as: UTF16.self)
        }

        public func format(_ v: Range<Date>) -> String {
            if _mosPosicional {
                let s = Int64(v.upperBound.timeIntervalSince(v.lowerBound).rounded(.down))
                return Duration.seconds(s).formatted(Duration.TimeFormatStyle(pattern: .hourMinuteSecond, locale: locale))
            }
            let valores = _mosValores(v)
            guard let menor = valores.last else { return "" }
            var mostrados = valores.filter { $0.1 != 0 }
            if mostrados.isEmpty { mostrados = [(menor.0, 0)] }
            let partes = mostrados.map { _mosCampoFormatado($0.0, $0.1) }
            var lista = Duration.UnitsFormatStyle(allowedUnits: [.seconds], width: style._mosLarguraLista)
            lista.locale = locale
            var result = lista._getFullListPattern(length: partes.count)
            for parte in partes.reversed() {
                guard let r = result._range(of: "{0}", anchored: false, backwards: true) else { break }
                result.replaceSubrange(r, with: parte)
            }
            return result
        }

        // MARK: igualdade e Codable (o isPositive entra junto)

        enum CodingKeys: String, CodingKey {
            case style, fields, calendar, locale, isPositive, positional
        }

        public init(from decoder: any Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            style = try c.decode(Style.self, forKey: .style)
            fields = try c.decodeIfPresent(Set<Field>.self, forKey: .fields)
            calendar = try c.decode(Calendar.self, forKey: .calendar)
            locale = try c.decode(Locale.self, forKey: .locale)
            _isPositive = try c.decodeIfPresent(Bool.self, forKey: .isPositive) ?? true
            _mosPosicional = try c.decodeIfPresent(Bool.self, forKey: .positional) ?? false
        }

        public func encode(to encoder: any Encoder) throws {
            var c = encoder.container(keyedBy: CodingKeys.self)
            try c.encode(style, forKey: .style)
            try c.encodeIfPresent(fields, forKey: .fields)
            try c.encode(calendar, forKey: .calendar)
            try c.encode(locale, forKey: .locale)
            try c.encode(_isPositive, forKey: .isPositive)
            if _mosPosicional { try c.encode(true, forKey: .positional) }
        }
    }
}

@available(macOS 12.0, iOS 15.0, tvOS 15.0, watchOS 8.0, *)
extension FormatStyle where Self == Date.ComponentsFormatStyle {
    public static func components(style: Date.ComponentsFormatStyle.Style, fields: Set<Date.ComponentsFormatStyle.Field>? = nil) -> Self {
        .init(style: style, fields: fields)
    }

    /// horas, minutos e segundos na posição ("1:02:05")
    public static var timeDuration: Date.ComponentsFormatStyle {
        var s = Date.ComponentsFormatStyle(style: .abbreviated, fields: [.hour, .minute, .second])
        s._mosPosicional = true
        return s
    }
}

// MARK: - DiscreteFormatStyle: o início da faixa fica fixo e o fim anda

@available(macOS 15, iOS 18, tvOS 18, watchOS 11, *)
extension Date.ComponentsFormatStyle : DiscreteFormatStyle {
    /// fronteira do passo do menor campo pedido em que o fim está: lower + componentes truncados (+ desloc no menor)
    func _mosFronteira(_ v: Range<Date>, desloc: Int) -> Date? {
        let valores = _mosValores(v)
        guard let menor = valores.last else { return nil }
        let campos = _mosCampos
        var dc = DateComponents()
        for (o, n) in valores {
            dc.setValue(n + (o == menor.0 ? desloc : 0), for: _mosComponente(o, em: campos))
        }
        return calendar.date(byAdding: dc, to: v.lowerBound)
    }

    public func discreteInput(before input: Range<Date>) -> Range<Date>? {
        guard input.upperBound > input.lowerBound, let b = _mosFronteira(input, desloc: 0) else { return nil }
        let fim = Date(timeIntervalSinceReferenceDate: b.timeIntervalSinceReferenceDate.nextDown)
        guard fim >= input.lowerBound else { return nil }
        return input.lowerBound ..< fim
    }

    public func discreteInput(after input: Range<Date>) -> Range<Date>? {
        guard let b = _mosFronteira(input, desloc: 1), b > input.upperBound else { return nil }
        return input.lowerBound ..< b
    }

    public func input(before input: Range<Date>) -> Range<Date>? {
        guard input.upperBound > input.lowerBound else { return nil }
        return input.lowerBound ..< Date(timeIntervalSinceReferenceDate: input.upperBound.timeIntervalSinceReferenceDate.nextDown)
    }

    public func input(after input: Range<Date>) -> Range<Date>? {
        guard input.upperBound < .distantFuture else { return nil }
        return input.lowerBound ..< Date(timeIntervalSinceReferenceDate: input.upperBound.timeIntervalSinceReferenceDate.nextUp)
    }
}

#endif // MOS_FI
