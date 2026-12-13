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

/// Numa extensão fora do módulo do `ForEach` (OpenSwiftUICore), como a do SDK: o nome mangled leva
/// "(extension in SwiftUI)" (…7ForEachVAAE6create…), que é o que o app importa.
extension ForEach {
    @usableFromInline
    internal static func create(_ data: Data, id: KeyPath<Data.Element, ID>, content: @escaping (Data.Element) -> Content) -> ForEach<Data, ID, Content> {
        ForEach(data, idGenerator: .keyPath(id), content: content)
    }
}
