// Casos do tools/markdown_hosttest.sh: cada markdown passa pelo AttributedString(markdown:) do macOS e pelo analisador
// do overlay (_MOSMarkdown); os runs (texto, inlinePresentationIntent, presentationIntent, link, imageURL) têm de bater.
import Foundation

func dump(_ a: AttributedString) -> String {
    var out = ""
    for r in a.runs {
        let t = String(a[r.range].characters).replacingOccurrences(of: "\n", with: "⏎")
        var line = "[\(t)]"
        if let i = r.inlinePresentationIntent { line += " inl=\(i.rawValue)" }
        if let p = r.presentationIntent { line += " pi=" + p.components.map { "\($0.kind.debugDescription)#\($0.identity)" }.joined(separator: ",") }
        if let l = r.link { line += " link=\(l.absoluteString)" }
        if let im = r.imageURL { line += " img=\(im.absoluteString)" }
        out += line + "\n"
    }
    return out
}

let casos: [(String, AttributedString.MarkdownParsingOptions.InterpretedSyntax)] = [
    ("Olá **mundo** e *itálico* com `código`.", .full),
    ("# Título\n\nParágrafo um\ncontinua aqui.\n\nOutro.", .full),
    ("- um\n- dois\n- três", .full),
    ("1. a\n2. b\n\n   mais b\n3. c", .full),
    ("> citação\n> segunda linha", .full),
    ("```swift\nlet x = 1\nprint(x)\n```\ndepois", .full),
    ("[link](https://exemplo.com) e <https://a.b/c>", .full),
    ("~~riscado~~ e ***ambos*** e __forte__ e _ênfase_", .full),
    ("linha  \nquebrada\\\nde novo", .full),
    ("| a | b |\n|:--|--:|\n| 1 | 2 |\n| 3 | 4 |", .full),
    ("Título\n===\n\nSub\n---", .full),
    ("- a\n  - b\n  - c\n- d", .full),
    ("***\n\ntexto", .full),
    ("um **dois** três\nquatro", .inlineOnly),
    ("um **dois**\n  três", .inlineOnlyPreservingWhitespace),
    ("*a **b** c*", .full),
    ("snake_case_name e 2*3*4", .full),
    ("![alt](img.png) &amp; &lt;x&gt; \\*esc\\*", .full),
    ("um\n  dois  \ntrês", .inlineOnly),
    ("# A #\n## B\n### C ###", .full),
    ("texto <b>html</b> fim", .full),
    ("- [x] tarefa\n- item **forte**", .full),
    ("    código indentado\n    linha 2\n\nfim", .full),
    ("~~~\nsem língua\n~~~", .full),
    ("> # título na citação\n> - item", .full),
    ("1) um\n2) dois", .full),
    ("5. cinco\n6. seis", .full),
    ("a\n\n\nb", .full),
    ("[texto **forte**](http://x.y \"tít\")", .full),
    ("e-mail <a@b.com>", .full),
    ("_a_b_ e __a__b", .full),
    ("**não fecha", .full),
    ("`` a ` b ``", .full),
    ("par\n- lista logo", .full),
    ("| x |\n|---|\n| y |", .full),
    ("[texto **forte**](http://x.y)", .full),
    ("[a *b*](u 'tt')", .full),
    ("**[link](http://z)**", .full),
    ("[`x` y](u)", .full),
    ("![*alt*](i.png)", .full),
    ("texto\n\n---\n\nfim", .full),
    ("* a\n\n* b", .full),
    ("> a\ncontinua", .full),
]
var ok = 0, bad = 0
for (src, syn) in casos {
    let o = AttributedString.MarkdownParsingOptions(interpretedSyntax: syn)
    let apple = try! AttributedString(markdown: src, options: o)
    var p = _MOSMarkdown(options: o, baseURL: nil)
    let mos = p.parse(src)
    let a = dump(apple), m = dump(mos)
    if a == m { ok += 1 } else {
        bad += 1
        print("=== DIFERE: \(src.debugDescription) (\(syn))\n--- macOS\n\(a)--- mOS\n\(m)")
    }
}
print("markdown: \(ok) iguais, \(bad) diferentes")
