// Casos do tools/fdn_predconv_hosttest.sh: cada #Predicate é convertido pelo _mosNSPredicate (o código do overlay)
// e pelo NSPredicate(_:) do Foundation do macOS; o teste compara o predicateFormat e a avaliação em 3 objetos.
import Foundation

final class Pessoa: NSObject {
    @objc dynamic var nome: String
    @objc dynamic var idade: Int
    @objc dynamic var nota: Double
    @objc dynamic var apelido: String?
    @objc dynamic var tags: [String]
    @objc dynamic var amigos: [Pessoa]
    init(_ nome: String, _ idade: Int, _ nota: Double, _ apelido: String?, _ tags: [String], _ amigos: [Pessoa]) {
        self.nome = nome; self.idade = idade; self.nota = nota; self.apelido = apelido; self.tags = tags; self.amigos = amigos
    }
}
extension Pessoa { var dobro: Int { idade * 2 } }   // sem @objc: sem caminho KVC
struct Opaco: Codable, Hashable, Sendable { var x = 1 }

let bia = Pessoa("bia", 8, 1.5, nil, [], [])   // tags vazias: o isEmpty
let ana = Pessoa("Ana", 34, 9.0, "aninha", ["a", "b"], [bia])
let caio = Pessoa("Caío", 17, 4.0, nil, ["c"], [ana, bia])
let objetos = [ana, bia, caio]

setvbuf(stdout, nil, _IOLBF, 0)
var ok = 0, falhas = 0
/// esperado: o texto do predicado, para os casos em que o NSPredicate(_:) do macOS cai (o first/last de coleção
/// aborta com "Array index out of range" no macOS 26); aí o oráculo é o NSPredicate(format:) do mesmo texto
func caso(_ nome: String, avaliar: Bool = true, esperado: String? = nil, _ p: Predicate<Pessoa>) {
    let apple = esperado.map { NSPredicate(format: $0) } ?? NSPredicate(p)
    let nosso = _mosNSPredicate(p) as? NSPredicate
    let fa = apple?.predicateFormat ?? "nil", fn = nosso?.predicateFormat ?? "nil"
    var igual = fa == fn
    if igual, avaliar, let a = apple, let n = nosso {
        for o in objetos where a.evaluate(with: o) != n.evaluate(with: o) { igual = false }
    }
    if igual { ok += 1; print("  ok \(nome): \(fn)") }
    else { falhas += 1; print("  FALHA \(nome):\n    apple: \(fa)\n    nosso: \(fn)") }
}

let limite = 30
let igual = ComparisonResult.orderedSame, antes = ComparisonResult.orderedAscending
let opaco = Opaco()
caso("comparação", #Predicate<Pessoa> { $0.idade > 30 })
caso("e/igual", #Predicate<Pessoa> { $0.nome == "Ana" && $0.idade >= 18 })
caso("ou/não", #Predicate<Pessoa> { !($0.idade < 5) || $0.nome != "x" })
caso("capturado", #Predicate<Pessoa> { $0.idade > limite })
caso("contains string", #Predicate<Pessoa> { $0.nome.contains("an") })
caso("starts(with:)", #Predicate<Pessoa> { $0.nome.starts(with: "A") })
caso("contains elemento", #Predicate<Pessoa> { $0.tags.contains("a") })
caso("contains(where:)", #Predicate<Pessoa> { $0.amigos.contains { $0.idade > 10 } })
caso("allSatisfy", #Predicate<Pessoa> { $0.amigos.allSatisfy { $0.idade > 5 } })
caso("filter.count", #Predicate<Pessoa> { $0.amigos.filter { $0.idade > 1 }.count > 1 })
caso("isEmpty", #Predicate<Pessoa> { $0.tags.isEmpty })
caso("count", #Predicate<Pessoa> { $0.tags.count == 2 })
caso("string count", #Predicate<Pessoa> { $0.nome.count == 3 })
caso("first", esperado: "tags[FIRST] == \"a\"", #Predicate<Pessoa> { $0.tags.first == "a" })
caso("last", esperado: "tags[LAST] == \"c\"", #Predicate<Pessoa> { $0.tags.last == "c" })
caso("aritmética", #Predicate<Pessoa> { $0.idade + 1 > 2 * 3 })
caso("subtração", #Predicate<Pessoa> { $0.idade - 10 < 0 })
caso("menos unário", #Predicate<Pessoa> { -$0.idade < -20 })
caso("divisão", #Predicate<Pessoa> { $0.nota / 2 > 1 })
caso("ClosedRange", #Predicate<Pessoa> { (1...20).contains($0.idade) })
// o macOS converte 1..<20 em BETWEEN {1, ..., 19} (a Range vira sequência) e a avaliação lança; o texto é o mesmo
caso("Range op", avaliar: false, #Predicate<Pessoa> { (1..<20).contains($0.idade) })
caso("nil coalesce", #Predicate<Pessoa> { ($0.apelido ?? "z") == "z" })
caso("flatMap", #Predicate<Pessoa> { $0.apelido.flatMap { $0.count > 3 } == true })
caso("ternário", #Predicate<Pessoa> { ($0.idade < 10 ? "x" : "y") == "x" })
caso("localizedStandardContains", #Predicate<Pessoa> { $0.nome.localizedStandardContains("cai") })
caso("caseInsensitiveCompare", #Predicate<Pessoa> { $0.nome.caseInsensitiveCompare("ANA") == igual })
caso("localizedCompare", #Predicate<Pessoa> { $0.nome.localizedCompare("b") == antes })
caso("subscript", avaliar: false, #Predicate<Pessoa> { $0.tags[0] == "a" })
caso("max", #Predicate<Pessoa> { $0.tags.max() == "c" })
caso("min", #Predicate<Pessoa> { $0.tags.min() == "a" })
caso("constante", #Predicate<Pessoa> { _ in true })
caso("valor colapsado", #Predicate<Pessoa> { _ in opaco.x == 1 })
caso("sem conversão", #Predicate<Pessoa> { $0.dobro > 10 })
print("fdn_predconv: \(ok) ok, \(falhas) FALHA(S)")
exit(falhas == 0 ? 0 : 1)
