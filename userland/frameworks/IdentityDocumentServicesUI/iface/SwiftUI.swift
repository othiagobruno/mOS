// mOS — só a interface que o IdentityDocumentServicesUI precisa do SwiftUI para compilar: o protocolo View (como em
// userland/frameworks/ExtensionKit/iface) e o ViewBuilder do parâmetro content da ISO18013MobileDocumentRequestScene,
// com o nome de módulo SwiftUI para os nomes mangled serem os da Apple. Vira só um .swiftmodule temporário
// (build-frameworks-objc.sh, pasta iface/); nada daqui é ligado: em execução os símbolos vêm do SwiftUI.framework.
public protocol View {
    associatedtype Body: View
    var body: Body { get }
}

@resultBuilder public struct ViewBuilder {
    public static func buildBlock<Content: View>(_ content: Content) -> Content { content }
}
