// Teste da conversão AttributedString ↔ NSAttributedString (userland/sdk/swift-objc/Foundation/AttributedStringNS.swift).
// Compilado contra o SDK da Apple. A saída no macOS é a referência, e o mOS tem de imprimir o mesmo.
import Foundation

enum Nivel: Int { case baixo = 1, alto = 2 }
enum NivelKey: AttributedStringKey { typealias Value = Nivel; static let name = "mos.nivel" }
enum NivelObjCKey: ObjectiveCConvertibleAttributedStringKey {
    typealias Value = Nivel; typealias ObjectiveCValue = NSNumber; static let name = "mos.nivelobjc" }
enum RotuloKey: AttributedStringKey { typealias Value = String; static let name = "mos.rotulo" }
struct MeuEscopo: AttributeScope {
    let nivel: NivelKey
    let nivelObjC: NivelObjCKey
    let rotulo: RotuloKey
    let foundation: AttributeScopes.FoundationAttributes
}

var ok = 0, total = 0
func confere(_ c: Bool, _ nome: String) { total += 1; if c { ok += 1 } else { print("FALHA:", nome) } }

let kLink = NSAttributedString.Key("NSLink")
let url = URL(string: "https://exemplo.com/a")!
let ns = NSMutableAttributedString(string: "olá mundo 🙂 fim")
ns.addAttribute(kLink, value: url, range: NSRange(location: 0, length: 3))
ns.addAttribute(NSAttributedString.Key("mos.rotulo"), value: "r1", range: NSRange(location: 4, length: 5))
ns.addAttribute(NSAttributedString.Key("mos.nivelobjc"), value: NSNumber(value: 2), range: NSRange(location: 10, length: 2))
ns.addAttribute(NSAttributedString.Key("mos.desconhecida"), value: "x", range: NSRange(location: 0, length: 16))

// 1. escopos padrão: a link entra, as chaves fora do escopo caem fora
let a = AttributedString(ns)
confere(String(a.characters) == "olá mundo 🙂 fim", "texto")
confere(a.runs.count == 2, "runs padrão \(a.runs.count)")
confere(a.runs.first?.link == url, "link")
let r0 = a[a.startIndex..<a.index(a.startIndex, offsetByCharacters: 3)]
confere(r0.runs.count == 1 && r0.link == url, "faixa do link")

// 2. com um escopo próprio (campo que é outro escopo incluso)
let b = try! AttributedString(ns, including: MeuEscopo.self)
var vistos: [String] = []
for run in b.runs {
    if let v = run[RotuloKey.self] { vistos.append("rotulo=\(v)") }
    if let v = run[NivelObjCKey.self] { vistos.append("nivel=\(v.rawValue)") }
    if run.link != nil { vistos.append("link") }
}
confere(vistos == ["link", "rotulo=r1", "nivel=2"], "escopo próprio \(vistos)")

// 3. valor que não converte: com escopo explícito, a conversão lança
let ruim = NSMutableAttributedString(string: "abc")
ruim.addAttribute(NSAttributedString.Key("mos.nivelobjc"), value: NSNumber(value: 9), range: NSRange(location: 0, length: 3))
var lancou = false
do { _ = try AttributedString(ruim, including: MeuEscopo.self) } catch { lancou = true }
confere(lancou, "erro de conversão")
// ... e sem escopo explícito, a chave cai fora sem erro (não é do escopo padrão)
confere(AttributedString(ruim).runs.count == 1, "padrão ignora")

// 4. volta: NSAttributedString(AttributedString)
var c = AttributedString("um dois")
c[c.startIndex..<c.index(c.startIndex, offsetByCharacters: 2)].link = url
c[c.index(c.startIndex, offsetByCharacters: 3)..<c.endIndex][RotuloKey.self] = "r2"
let volta = NSAttributedString(c)
confere(volta.string == "um dois", "volta texto")
var ef = NSRange()
confere(volta.attribute(kLink, at: 0, effectiveRange: &ef) as? URL == url && ef.length == 2, "volta link \(ef)")
confere(volta.attribute(NSAttributedString.Key("mos.rotulo"), at: 4, effectiveRange: nil) == nil, "volta padrão sem rotulo")
let volta2 = try! NSAttributedString(c, including: MeuEscopo.self)
confere(volta2.attribute(NSAttributedString.Key("mos.rotulo"), at: 4, effectiveRange: nil) as? String == "r2", "volta escopo")

// 5. objectiveCValue do RawRepresentable Int
var d = AttributedString("z")
d[NivelObjCKey.self] = .baixo
let volta3 = try! NSAttributedString(d, including: MeuEscopo.self)
confere((volta3.attribute(NSAttributedString.Key("mos.nivelobjc"), at: 0, effectiveRange: nil) as? NSNumber)?.intValue == 1, "objc int")

// 6. dicionário ↔ AttributeContainer
let cont = AttributeContainer([kLink: url, NSAttributedString.Key("mos.desconhecida"): 1])
confere(cont.link == url, "container link")
let dic = Dictionary(cont)
confere(dic.count == 1 && dic[kLink] as? URL == url, "dicionário \(dic.count)")

print("attributedstring-ns: \(ok)/\(total)")
