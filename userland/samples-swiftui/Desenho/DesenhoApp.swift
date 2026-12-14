// mOS — app de teste das APIs de desenho e acessibilidade do SwiftUI (lotes 10 e 11 da frente swiftui), compilado
// com o swiftc do Xcode contra o MacOSX.sdk como um app de terceiros:
//   xcrun swiftc -target x86_64-apple-macos15.4 -parse-as-library DesenhoApp.swift -o Desenho
// Mostra: Image(size:renderer:), Canvas com withCGContext, List(_:editActions:rowContent:) com Binding,
// textRenderer, accessibilityCustomContent e #Preview.
import SwiftUI

struct Tarefa: Identifiable {
    let id: Int
    var nome: String
    var feita: Bool
}

struct RendererSimples: TextRenderer {
    func draw(layout: Text.Layout, in ctx: inout GraphicsContext) {
        for linha in layout { ctx.draw(linha) }
    }
}

@main
struct DesenhoApp: App {
    var body: some Scene {
        WindowGroup("Desenho") { Conteudo() }
    }
}

struct Conteudo: View {
    @State private var tarefas = [Tarefa(id: 1, nome: "Primeira", feita: false),
                                  Tarefa(id: 2, nome: "Segunda", feita: true)]
    @State private var controle = false
    @State private var toques = 0

    var body: some View {
        HStack(alignment: .top, spacing: 16) {
            VStack(alignment: .leading, spacing: 8) {
                Text("Image(size:)")
                Image(size: CGSize(width: 80, height: 80)) { ctx in
                    ctx.fill(Path(ellipseIn: CGRect(x: 0, y: 0, width: 80, height: 80)), with: .color(.red))
                    ctx.stroke(Path(CGRect(x: 20, y: 20, width: 40, height: 40)), with: .color(.blue), lineWidth: 4)
                }
                Text("withCGContext")
                Canvas { ctx, size in
                    ctx.withCGContext { cg in
                        cg.setFillColor(CGColor(red: 0, green: 0.6, blue: 0, alpha: 1))
                        cg.fill(CGRect(x: 10, y: 10, width: 60, height: 30))
                    }
                }
                .frame(width: 80, height: 50)
                .border(.gray)
                Text("Renderer").textRenderer(RendererSimples())
                    .accessibilityCustomContent("Tipo", "Teste")
            }
            VStack(alignment: .leading) {
                Button("Botão: \(toques)") { toques += 1 }
                Text("Toque: \(toques)").onTapGesture { toques += 10 }
                Toggle("Controle: \(controle ? "sim" : "não")", isOn: $controle)
                Text("Feitas: \(tarefas.filter(\.feita).count)")
                List($tarefas, editActions: .all) { $t in
                    Toggle(t.nome, isOn: $t.feita)
                }
                .frame(width: 200, height: 120)
            }
        }
        .padding()
    }
}

#Preview("Conteúdo") {
    Conteudo()
}
