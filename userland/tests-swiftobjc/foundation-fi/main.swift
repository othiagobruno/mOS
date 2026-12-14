// mOS — teste do FoundationInternationalization no Foundation Swift (tools/build-swift-foundation-objc.sh, MOS_FI):
// formatos de número, data, duração, lista e tamanho, a leitura de números e o Locale/Calendar pela ICU. As respostas
// esperadas são as do Foundation do macOS (conferidas rodando este mesmo arquivo no macOS). Locale e fuso fixos.
// Montagem: tools/test-foundation-fi.sh.
import Foundation

let enUS = Locale(identifier: "en_US")
let ptBR = Locale(identifier: "pt_BR")
let gmt = TimeZone(identifier: "GMT")!
var ok = 0, total = 0
func confere(_ nome: String, _ obtido: String, _ esperado: String) {
    total += 1
    if obtido == esperado { ok += 1 } else { print("FALHA \(nome): \"\(obtido)\" (esperado \"\(esperado)\")") }
}

// números
confere("int en_US", 1234567.formatted(.number.locale(enUS)), "1,234,567")
confere("int pt_BR", 1234567.formatted(.number.locale(ptBR)), "1.234.567")
confere("double", 3.14159.formatted(.number.precision(.fractionLength(2)).locale(enUS)), "3.14")
confere("percent", 0.256.formatted(.percent.locale(enUS)), "25.6%")
confere("moeda", 12.5.formatted(.currency(code: "USD").locale(enUS)), "$12.50")
confere("moeda pt_BR", 12.5.formatted(.currency(code: "BRL").locale(ptBR)), "R$\u{a0}12,50")
confere("decimal", Decimal(string: "1234.5")!.formatted(.number.locale(enUS)), "1,234.5")
confere("parse int", String(describing: try? Int("1,234", format: .number.locale(enUS))), "Optional(1234)")
confere("parse double", String(describing: try? Double("2,5", format: .number.locale(ptBR))), "Optional(2.5)")

// datas (fuso GMT)
let d = Date(timeIntervalSince1970: 1_700_000_000)   // 2023-11-14 22:13:20 GMT
var ds = Date.FormatStyle(date: .numeric, time: .omitted, locale: enUS, timeZone: gmt)
confere("data numérica", d.formatted(ds), "11/14/2023")
ds = Date.FormatStyle(date: .long, time: .shortened, locale: ptBR, timeZone: gmt)
confere("data longa pt_BR", d.formatted(ds), "14 de novembro de 2023 às 22:13")
confere("iso8601", d.formatted(.iso8601), "2023-11-14T22:13:20Z")
confere("partes", d.formatted(Date.FormatStyle(locale: enUS, timeZone: gmt).year().month(.wide).day()), "November 14, 2023")

// duração
confere("duração tempo", Duration.seconds(3725).formatted(.time(pattern: .hourMinuteSecond)), "1:02:05")
confere("duração unidades", Duration.seconds(3725).formatted(.units(allowed: [.hours, .minutes, .seconds], width: .abbreviated).locale(enUS)), "1 hr, 2 min, 5 sec")

// lista e tamanho
confere("lista en", ["a", "b", "c"].formatted(.list(type: .and).locale(enUS)), "a, b, and c")
confere("lista pt", ["a", "b", "c"].formatted(.list(type: .and).locale(ptBR)), "a, b e c")
confere("bytes", Int64(1_500_000).formatted(.byteCount(style: .decimal).locale(enUS)), "1.5 MB")

// Locale e Calendar
confere("nome do idioma", ptBR.localizedString(forLanguageCode: "en") ?? "nil", "inglês")
confere("nome da região", enUS.localizedString(forRegionCode: "BR") ?? "nil", "Brazil")
confere("maximal", Locale.Language(identifier: "zh-TW").maximalIdentifier, "zh-Hant-TW")
var cal = Calendar(identifier: .gregorian)
cal.locale = ptBR
confere("meses pt_BR", cal.monthSymbols.first ?? "nil", "janeiro")
cal.timeZone = gmt
confere("componente", String(cal.component(.weekday, from: d)), "3")

// Date.ComponentsFormatStyle (o completo do overlay, DateComponentsFormatStyle.swift)
do {
    var cg = Calendar(identifier: .gregorian)
    cg.timeZone = gmt
    func faixa(_ s: TimeInterval) -> Range<Date> { d ..< d.addingTimeInterval(s) }
    func comp(_ st: Date.ComponentsFormatStyle.Style, _ l: Locale, _ fs: Set<Date.ComponentsFormatStyle.Field>?, _ s: TimeInterval) -> String {
        Date.ComponentsFormatStyle(style: st, locale: l, calendar: cg, fields: fs).format(faixa(s))
    }
    let hm: Set<Date.ComponentsFormatStyle.Field> = [.hour, .minute]
    confere("componentes wide", comp(.wide, enUS, hm, 9000), "2 hours, 30 minutes")
    confere("componentes abreviados", comp(.abbreviated, enUS, hm, 9000), "2 hr, 30 min")
    confere("componentes condensados", comp(.condensedAbbreviated, enUS, hm, 9000), "2hr 30min")
    confere("componentes estreitos", comp(.narrow, enUS, hm, 9000), "2h 30m")
    confere("componentes por extenso", comp(.spellOut, enUS, hm, 9000), "two hours, thirty minutes")
    confere("componentes pt_BR", comp(.wide, ptBR, hm, 9000), "2 horas e 30 minutos")
    confere("componentes sem campos", comp(.wide, enUS, nil, 93784), "1 day, 2 hours, 3 minutes, 4 seconds")
    confere("componentes zero", comp(.wide, enUS, hm, 0), "0 minutes")
    confere("componentes singular", comp(.wide, enUS, hm, 60), "1 minute")
    confere("componentes mês", comp(.wide, enUS, [.month, .day], 86400 * 40), "1 month, 10 days")
    confere("componentes ano", comp(.abbreviated, enUS, [.year, .month, .week, .day], 86400 * 400), "1 yr, 1 mth, 4 days")
    confere("timeDuration", Date.ComponentsFormatStyle.timeDuration.calendar(cg).locale(enUS).format(faixa(3725)), "1:02:05")
    confere("components(style:)", faixa(7200).formatted(.components(style: .wide, fields: [.hour]).locale(enUS).calendar(cg)), "2 hours")
    let ms = Date.ComponentsFormatStyle(style: .wide, locale: enUS, calendar: cg, fields: [.minute, .second])
    let depois = ms.discreteInput(after: faixa(90))!
    confere("discreteInput(after:)", "\(depois.lowerBound == d) \(depois.upperBound.timeIntervalSince(d))", "true 91.0")
    // o macOS dá 2 ulps antes da fronteira de 90 s e o mOS 1: os dois são "o maior valor antes, com outro texto"
    let antes = ms.discreteInput(before: faixa(90))!
    let distancia = 90 - antes.upperBound.timeIntervalSince(d)
    confere("discreteInput(before:)", "\(antes.lowerBound == d) \(distancia > 0 && distancia < 1e-6) \(ms.format(antes))", "true true 1 minute, 29 seconds")
    // sem o segundo em pt_BR: o CLDR da ICU 74.2 do mOS abrevia "s" e o do macOS 26, mais novo, "seg"
    for (id, esperado, campos) in [("pt_BR", "2h 30min", [Date.ComponentsFormatStyle.Field.hour, .minute]),
                                   ("de_DE", "2Std. 30Min. 7Sek.", [.hour, .minute, .second]),
                                   ("fr_FR", "2\u{202f}h 30\u{a0}min 7\u{202f}s", [.hour, .minute, .second])] {
        confere("componentes condensados \(id)", Date.ComponentsFormatStyle(style: .condensedAbbreviated, locale: Locale(identifier: id), calendar: cg,
                fields: Set(campos)).format(faixa(9007)), esperado)
    }
    confere("Duration condensado", Duration.seconds(9007).formatted(.units(allowed: [.hours, .minutes, .seconds], width: .condensedAbbreviated).locale(enUS)), "2 hr 30 min 7 sec")
    confere("isPositive padrão", "\(ms.isPositive)", "true")
    let volta = try! JSONDecoder().decode(Date.ComponentsFormatStyle.self, from: try! JSONEncoder().encode(ms))
    confere("Codable", "\(volta == ms)", "true")
}

print("foundation-fi: \(ok)/\(total) ok")
