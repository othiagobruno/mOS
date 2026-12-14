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

print("foundation-fi: \(ok)/\(total) ok")
