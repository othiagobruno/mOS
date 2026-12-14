// Exemplo dos estilos de botão do SwiftUI, para comparar com o kit de interface do macOS 27: padrão, tingido,
// destrutivo, proeminente, proeminente destrutivo e sem borda, nos estados normal e desabilitado.
// Compilado com o swiftc do Xcode contra o MacOSX.sdk, como um app de terceiros:
//   xcrun swiftc -target x86_64-apple-macos14.0 -parse-as-library BotoesApp.swift -o Botoes
import SwiftUI

struct Linha: View {
    var desabilitado: Bool
    var body: some View {
        HStack(spacing: 13) {
            Button("Label") {}.buttonStyle(.bordered)
            Button("Label") {}.buttonStyle(.bordered).tint(.blue)
            Button("Label", role: .destructive) {}.buttonStyle(.bordered)
            Button("Label") {}.buttonStyle(.borderedProminent)
            Button("Label", role: .destructive) {}.buttonStyle(.borderedProminent)
            Button("Label") {}.buttonStyle(.borderless)
        }
        .disabled(desabilitado)
    }
}

struct Conteudo: View {
    @State private var cliques = 0
    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Linha(desabilitado: false)
            Linha(desabilitado: true)
            Button("Cliques: \(cliques)") { cliques += 1 }
            // as mesmas linhas no esquema escuro, sobre o fundo escuro de janela
            VStack(alignment: .leading, spacing: 12) {
                Linha(desabilitado: false)
                Linha(desabilitado: true)
            }
            .padding(12)
            .background(Color(white: 0.12))
            .environment(\.colorScheme, .dark)
        }
        .padding(20)
    }
}

@main
struct BotoesApp: App {
    var body: some Scene {
        WindowGroup("Botões") { Conteudo() }
    }
}
