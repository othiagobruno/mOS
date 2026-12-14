// mOS — app SwiftUI mínimo, compilado pelo swiftc do Xcode contra o SDK da Apple, como um app de terceiros:
// App, WindowGroup, @StateObject/@Published, @State, VStack/HStack/List/Button e onAppear. Encerra sozinho (exit 0).
// O teste (userland/teste.c) o chama no autoteste se /Sistema/Programas/swiftuiteste existir.
//   xcrun swiftc -parse-as-library -target x86_64-apple-macos26 -O userland/tests-swiftrt/swiftui/main.swift -o swiftuiteste
import SwiftUI
import Foundation

final class Modelo: ObservableObject { @Published var contagem = 0 }

struct Raiz: View {
    @StateObject var modelo = Modelo()
    @State var nome = "mOS"
    var body: some View {
        VStack(spacing: 8) {
            Text("Olá, \(nome)").font(.title)
            HStack { Text("contagem"); Text("\(modelo.contagem)") }
            Button("mais") { modelo.contagem += 1 }
            List(0..<3, id: \.self) { Text("linha \($0)") }
        }
        .padding()
        .onAppear {
            print("swiftui: onAppear"); fflush(stdout)
            modelo.contagem = 2
            DispatchQueue.main.asyncAfter(deadline: .now() + 1) {
                print("swiftui: contagem \(modelo.contagem)")
                print("swiftui: APROVADO"); fflush(stdout)
                exit(0)
            }
        }
    }
}

@main
struct AppTeste: App {
    init() { print("swiftui: App.init"); fflush(stdout) }
    var body: some Scene { WindowGroup { Raiz() } }
}
