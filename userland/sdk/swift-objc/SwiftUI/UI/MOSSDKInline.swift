// mOS — entradas que o código inline do SDK da Apple chama (@usableFromInline internal no .swiftinterface do
// SwiftUI): o app compila o corpo inline e importa estes nomes do framework, que o OpenSwiftUI não tem.

@available(macOS 14.5, *)
extension WindowGroup {
    /// O `WindowGroup { ... }` do SDK (macOS 14.5+) chega aqui: o conteúdo é criado sob demanda, por janela.
    @usableFromInline
    nonisolated internal init(id: String? = nil, title: Text? = nil, lazyContent: @escaping () -> Content) {
        self.content = .lazy(lazyContent)
        self.id = id
        self.title = title
    }
}
