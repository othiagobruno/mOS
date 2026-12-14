// mOS — teste das fatias de compatibilidade do SwiftUI (UI/MOSFrenteCompat.swift e Core/MOSFrenteCompatCore.swift):
// seleção de AttributedString, restrições de formatação e as views de documento e de busca hospedadas num
// NSHostingView. Liga como um app da Apple contra o SwiftUI.framework do mOS, como o tests-swiftobjc/swiftui.
// Placar: "swiftui-compat: N/N ok".
import AppKit
import OpenSwiftUI
import UniformTypeIdentifiers

var total = 0, passou = 0
func check(_ ok: Bool, _ what: String) {
    total += 1
    if ok { passou += 1; print("  ok   \(what)") } else { print("  FALHA \(what)") }
}

func texto(_ s: AttributedString) -> String { String(s.characters) }

// MARK: AttributedTextSelection

do {
    var s = AttributedString("abc")
    let vazia = AttributedTextSelection()
    if case let .insertionPoint(i) = vazia.indices(in: s) { check(i == s.endIndex, "seleção vazia: ponto no fim") }
    else { check(false, "seleção vazia: ponto no fim") }

    var sel = AttributedTextSelection(insertionPoint: s.endIndex)
    s.replaceSelection(&sel, withCharacters: "d")
    check(texto(s) == "abcd", "replaceSelection no ponto de inserção: \(texto(s))")
    if case let .insertionPoint(i) = sel.indices(in: s) {
        check(s.characters.distance(from: s.startIndex, to: i) == 4, "o ponto anda para depois do texto novo")
    } else { check(false, "o ponto anda para depois do texto novo") }

    var faixa = AttributedTextSelection(range: s.startIndex ..< s.characters.index(s.startIndex, offsetBy: 2))
    s.replaceSelection(&faixa, withCharacters: "X")
    check(texto(s) == "Xcd", "replaceSelection numa faixa: \(texto(s))")
    if case let .insertionPoint(i) = faixa.indices(in: s) {
        check(s.characters.distance(from: s.startIndex, to: i) == 1, "a faixa vira o ponto depois do X")
    } else { check(false, "a faixa vira o ponto depois do X") }

    var t = AttributedString("olá mundo")
    var sel2 = AttributedTextSelection(range: t.characters.index(t.startIndex, offsetBy: 4) ..< t.endIndex)
    t.transform(updating: &sel2) { $0.characters.insert(contentsOf: ">> ", at: $0.startIndex) }
    check(texto(t) == ">> olá mundo", "transform(updating:) edita o texto")
    if case let .ranges(r) = sel2.indices(in: t), let f = r.ranges.first {
        check(String(t[f].characters) == "mundo", "transform leva a faixa junto com o texto: \(String(t[f].characters))")
    } else { check(false, "transform leva a faixa junto com o texto") }
    check(AttributedTextSelection(range: s.startIndex ..< s.endIndex) == AttributedTextSelection(range: s.startIndex ..< s.endIndex),
          "seleções iguais são ==")
}

// MARK: AttributedTextFormatting

struct SoVermelho: AttributedTextFormattingDefinition {
    typealias Scope = AttributeScopes.SwiftUIAttributes
    var body: some AttributedTextFormattingDefinition<Scope> {
        ValueConstraint(for: \.foregroundColor, values: [nil, .red], default: nil)
    }
}

struct Composta: AttributedTextFormattingDefinition {
    typealias Scope = AttributeScopes.SwiftUIAttributes
    var semFundo: Bool
    var body: some AttributedTextFormattingDefinition<Scope> {
        ValueConstraint(for: \.foregroundColor, values: [nil, .red], default: .red)
        if semFundo {
            ValueConstraint(for: \.backgroundColor, values: [nil], default: nil)
        }
    }
}

do {
    var a = AttributedString("azul")
    a.foregroundColor = .blue
    var b = AttributedString(" vermelho")
    b.foregroundColor = .red
    var s = a + b
    SoVermelho().constrain(&s)
    let cores = s.runs.map { $0.foregroundColor }
    check(cores.count == 2 && cores[0] == nil && cores[1] == .red, "ValueConstraint: azul volta ao padrão, vermelho fica")

    var c = AttributedString("x")
    c.foregroundColor = .green
    c.backgroundColor = .yellow
    var c2 = c
    Composta(semFundo: true).constrain(&c)
    check(c.runs.first?.foregroundColor == .red && c.runs.first?.backgroundColor == nil,
          "tupla + if: cor vai ao padrão e o fundo sai")
    Composta(semFundo: false).constrain(&c2)
    check(c2.runs.first?.foregroundColor == .red && c2.runs.first?.backgroundColor == .yellow,
          "sem o ramo do if o fundo fica")

    var cont = AttributeContainer()
    cont.foregroundColor = .blue
    SoVermelho().constrain(&cont)
    check(cont.foregroundColor == nil, "constrain num AttributeContainer")
    let r1 = AttributedTextFormatting.ValueConstraint(for: \AttributeScopes.SwiftUIAttributes.foregroundColor, values: [nil, .red], default: nil)
    let r2 = AttributedTextFormatting.ValueConstraint(for: \AttributeScopes.SwiftUIAttributes.foregroundColor, values: [nil, .red], default: nil)
    check(r1 == r2 && r1.hashValue == r2.hashValue, "ValueConstraint é Hashable por valores e padrão")
}

// MARK: views hospedadas

struct Nota: FileDocument {
    static var readableContentTypes: [UTType] { [.plainText] }
    var texto = ""
    init() {}
    init(configuration: ReadConfiguration) throws {}
    func fileWrapper(configuration: WriteConfiguration) throws -> FileWrapper { FileWrapper(regularFileWithContents: Data()) }
}

struct Marca: Identifiable, Hashable { let id: Int }

func hospedar<V: View>(_ nome: String, _ v: V) {
    let host = NSHostingView(rootView: v)
    host.setFrameSize(NSSize(width: 480, height: 360))
    host.layout()
    let f = host.fittingSize
    check(f.width > 0 && f.height > 0, "\(nome) hospeda e mede (\(Int(f.width))x\(Int(f.height)))")
}

hospedar("NewDocumentButton", NewDocumentButton("Novo"))
hospedar("DocumentLaunchView", DocumentLaunchView("Minhas notas", for: [.plainText]) {
    NewDocumentButton("Nova nota")
} onDocumentOpen: { url in
    Text(url.lastPathComponent)
})

struct Busca: View {
    @State var texto = ""
    @State var marcas = [Marca(id: 1)]
    var body: some View {
        List { Text("item") }
            .searchable(text: $texto, tokens: $marcas, prompt: "Buscar") { m in Text("#\(m.id)") }
    }
}
hospedar("searchable com tokens", Busca())

_ = DocumentGroup(newDocument: Nota()) { arq in Text(arq.document.texto) }
check(true, "DocumentGroup(newDocument:) monta")
_ = AlertScene("Aviso", isPresented: .constant(true)) { Button("OK") {} }
check(true, "AlertScene monta")

print("swiftui-compat: \(passou)/\(total) ok")
exit(passou == total ? 0 : 1)
