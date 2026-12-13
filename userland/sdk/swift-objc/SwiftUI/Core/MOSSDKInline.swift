// mOS — entradas que o código inline do SDK da Apple chama (@usableFromInline internal no .swiftinterface do
// SwiftUICore, macOS 26): o `ForEach(...)` do app compila para estes `create`, que o OpenSwiftUI não tem.
// Sem `Content: View` na extensão, como no SDK: a restrição entra no nome mangled.

extension ForEach where ID == Data.Element.ID, Data.Element: Identifiable {
    @usableFromInline
    internal static func create(_ data: Data, content: @escaping (Data.Element) -> Content) -> ForEach<Data, ID, Content> {
        ForEach(data, idGenerator: .keyPath(\.id), content: content)
    }
}

extension ForEach {
    @usableFromInline
    internal static func create(_ data: Data, id: KeyPath<Data.Element, ID>, content: @escaping (Data.Element) -> Content) -> ForEach<Data, ID, Content> {
        ForEach(data, idGenerator: .keyPath(id), content: content)
    }
}

extension ForEach where Data == Range<Int>, ID == Int {
    @usableFromInline
    internal static func create(_ data: Range<Int>, content: @escaping (Int) -> Content) -> ForEach<Data, ID, Content> {
        ForEach(data, idGenerator: .offset, content: content)
    }
}
