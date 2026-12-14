// Exemplo da família Tab do SwiftUI (macOS 15): TabView com Tab, TabSection, badge e seleção tipada, e @SceneStorage.
// Compilado com o swiftc do Xcode contra o MacOSX.sdk, como um app de terceiros:
//   xcrun swiftc -target x86_64-apple-macos15.4 -parse-as-library AbasApp.swift -o Abas
import SwiftUI

enum Aba: Hashable {
    case inicio, notas, ajustes
}

struct Conteudo: View {
    @State private var aba: Aba = .inicio
    @SceneStorage("abas.contador") private var contador = 0

    var body: some View {
        TabView(selection: $aba) {
            Tab("Início", systemImage: "house", value: Aba.inicio) {
                VStack(spacing: 12) {
                    Text("Aba Início")
                    Text("Contador: \(contador)")
                    Button("Somar") { contador += 1 }
                    Button("Ir para Ajustes") { aba = .ajustes }
                }
                .padding()
            }
            .badge(3)
            TabSection("Mais") {
                Tab("Notas", systemImage: "note.text", value: Aba.notas) {
                    Text("Aba Notas")
                }
                Tab("Ajustes", systemImage: "gear", value: Aba.ajustes) {
                    Text("Aba Ajustes")
                }
                .disabled(false)
            }
        }
        .frame(minWidth: 360, minHeight: 240)
    }
}

@main
struct AbasApp: App {
    var body: some Scene {
        WindowGroup("Abas") {
            Conteudo()
        }
    }
}
