// mOS — lote 42 do SwiftUI: inits e membros públicos do SwiftUI do SDK que o mOS ainda não tinha, com as assinaturas do
// x86_64-apple-macos.swiftinterface do SwiftUI.
//  - NavigationSplitView com preferredCompactColumn: no Mac as colunas ficam lado a lado e a coluna preferida no modo
//    compacto não se aplica, como no init com columnVisibility que já existia.
//  - ContentUnavailableView(_:image:description:) com o nome de uma imagem do bundle, e o .search sem texto.
public import Foundation

@available(macOS 14.0, *)
extension NavigationSplitView {
    public init(columnVisibility: Binding<NavigationSplitViewVisibility>,
                preferredCompactColumn: Binding<NavigationSplitViewColumn>,
                @ViewBuilder sidebar: () -> Sidebar, @ViewBuilder content: () -> Content,
                @ViewBuilder detail: () -> Detail) {
        self.init(columnVisibility: columnVisibility, sidebar: sidebar, content: content, detail: detail)
    }

    public init(preferredCompactColumn: Binding<NavigationSplitViewColumn>,
                @ViewBuilder sidebar: () -> Sidebar, @ViewBuilder content: () -> Content,
                @ViewBuilder detail: () -> Detail) {
        self.init(sidebar: sidebar, content: content, detail: detail)
    }

    public init(preferredCompactColumn: Binding<NavigationSplitViewColumn>,
                @ViewBuilder sidebar: () -> Sidebar, @ViewBuilder detail: () -> Detail) where Content == EmptyView {
        self.init(sidebar: sidebar, detail: detail)
    }
}

@available(macOS 14.0, *)
extension ContentUnavailableView where Label == OpenSwiftUI.Label<Text, Image>, Description == Text?, Actions == EmptyView {
    public init(_ title: LocalizedStringKey, image name: String, description: Text? = nil) {
        self.init(label: { OpenSwiftUI.Label(title, image: name) }, description: { description })
    }

    @_disfavoredOverload
    public init<S>(_ title: S, image name: String, description: Text? = nil) where S: StringProtocol {
        self.init(label: { OpenSwiftUI.Label(title, image: name) }, description: { description })
    }
}

@available(macOS 14.0, *)
extension ContentUnavailableView
    where Label == SearchUnavailableContent.Label, Description == SearchUnavailableContent.Description,
          Actions == SearchUnavailableContent.Actions {
    /// O estado vazio da busca sem o texto buscado.
    public static var search: ContentUnavailableView<Label, Description, Actions> {
        search(text: "")
    }
}
