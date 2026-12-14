// mOS — DeveloperToolsSupport: os recursos de catálogo que o Xcode gera para os apps (GeneratedAssetSymbols:
// ImageResource.minhaImagem, ColorResource.minhaCor). AppKit (NSImage/NSColor(resource:)) e SwiftUI
// (Image/Color(_:)) leem o nome e o bundle daqui.

import Foundation
import CoreGraphics

/// Uma imagem de um catálogo de recursos, pelo nome e pelo bundle.
public struct ImageResource: Hashable, @unchecked Sendable {
    public let name: String
    public let bundle: Bundle
    public init(name: String, bundle: Bundle) {
        self.name = name
        self.bundle = bundle
    }
}

/// Uma cor de um catálogo de recursos, pelo nome e pelo bundle.
public struct ColorResource: Hashable, @unchecked Sendable {
    public let name: String
    public let bundle: Bundle
    public init(name: String, bundle: Bundle) {
        self.name = name
        self.bundle = bundle
    }
}

// MARK: - prévias (#Preview)
//
// A macro #Preview do Xcode gera no binário do app um tipo que conforma a PreviewRegistry, com makePreview() montando
// uma Preview. O mOS não tem o canvas do Xcode: a Preview guarda o nome, os traços e o corpo, e ninguém a desenha.
// Os tipos existem para o app carregar (os descritores do protocolo e dos métodos entram na ABI do app).

/// Uma prévia: o nome, os traços e o corpo que a macro #Preview recebeu.
@MainActor
public struct Preview: @unchecked Sendable {
    public let _mosNome: String?
    public let _mosTracos: [Any]
    public let _mosCorpo: (@MainActor () -> Any)?

    /// Usado pelos frameworks de UI (o init com corpo de View fica no SwiftUI, como na Apple).
    nonisolated public init(_mosNome nome: String?, tracos: [Any], corpo: (@MainActor () -> Any)?) {
        _mosNome = nome
        _mosTracos = tracos
        _mosCorpo = corpo
    }

    /// Os traços de uma prévia de view.
    public enum ViewTraits {}
}

/// Um traço de prévia (layout, orientação...), para o tipo de prévia T.
@MainActor
public struct PreviewTrait<T>: @unchecked Sendable {
    enum Tipo {
        case layoutPadrao, ajustado, fixo(CGFloat, CGFloat, CGFloat?), retrato, paisagemEsquerda, paisagemDireita,
             retratoInvertido, acessoAssistido
    }
    let tipos: [Tipo]
    nonisolated init(tipos: [Tipo]) { self.tipos = tipos }

    public init(_ traits: PreviewTrait<T>...) { tipos = traits.flatMap(\.tipos) }
}

extension PreviewTrait where T == Preview.ViewTraits {
    public static var defaultLayout: PreviewTrait<Preview.ViewTraits> { .init(tipos: [.layoutPadrao]) }
    public static var sizeThatFitsLayout: PreviewTrait<Preview.ViewTraits> { .init(tipos: [.ajustado]) }
    public static func fixedLayout(width: CGFloat, height: CGFloat) -> PreviewTrait<T> { .init(tipos: [.fixo(width, height, nil)]) }
    public static func fixedLayout(width: CGFloat, height: CGFloat, depth: CGFloat) -> PreviewTrait<T> {
        .init(tipos: [.fixo(width, height, depth)])
    }
    public static var portrait: PreviewTrait<Preview.ViewTraits> { .init(tipos: [.retrato]) }
    public static var landscapeLeft: PreviewTrait<Preview.ViewTraits> { .init(tipos: [.paisagemEsquerda]) }
    public static var landscapeRight: PreviewTrait<Preview.ViewTraits> { .init(tipos: [.paisagemDireita]) }
    public static var portraitUpsideDown: PreviewTrait<Preview.ViewTraits> { .init(tipos: [.retratoInvertido]) }
    public static var assistiveAccess: PreviewTrait<Preview.ViewTraits> { .init(tipos: [.acessoAssistido]) }
}

/// O tipo que a macro #Preview gera: onde a prévia está no fonte e como montá-la.
public protocol PreviewRegistry {
    static var fileID: String { get }
    static var line: Int { get }
    static var column: Int { get }
    @MainActor static func makePreview() throws -> Preview
    static var preview: Preview { get }
}

extension PreviewRegistry {
    public static var preview: Preview {
        let montada: Preview? = MainActor.assumeIsolated { try? makePreview() }
        return montada ?? Preview(_mosNome: nil, tracos: [], corpo: nil)
    }
}

/// O erro que uma prévia lança quando não pode ser mostrada.
public struct PreviewUnavailable: Error {
    public init() {}
}

/// Os argumentos de uma prévia parametrizada.
public struct PreviewArguments<T>: Sendable {}

/// Uma câmera de prévia 3D. O mOS não tem prévias 3D.
public struct PreviewCamera: Sendable {}

@resultBuilder
public struct PreviewCameraBuilder {
    public static func buildExpression(_ camera: PreviewCamera) -> [PreviewCamera] { [camera] }
    public static func buildExpression(_ cameras: [PreviewCamera]) -> [PreviewCamera] { cameras }
    public static func buildPartialBlock(first: [PreviewCamera]) -> [PreviewCamera] { first }
    public static func buildPartialBlock(accumulated: [PreviewCamera], next: [PreviewCamera]) -> [PreviewCamera] { accumulated + next }
    public static func buildArray(_ components: [[PreviewCamera]]) -> [PreviewCamera] { components.flatMap { $0 } }
}

/// O construtor do corpo de uma prévia: fica com o primeiro conteúdo.
@resultBuilder
public struct PreviewBodyBuilder<Content>: Sendable {
    public static func buildBlock(_ content: Content) -> Content { content }
    public static func buildBlock(_ contents: Content...) -> Content { contents[0] }
    public static func buildOptional(_ content: Content?) -> Content { content! }
    public static func buildEither(first: Content) -> Content { first }
    public static func buildEither(second: Content) -> Content { second }
    public static func buildLimitedAvailability(_ content: Content) -> Content { content }
}

@resultBuilder
public struct PreviewMacroBodyBuilder<Content>: Sendable {
    public static func buildBlock(_ content: Content) -> Content { content }
    public static func buildBlock(_ contents: Content...) -> Content { contents[0] }
    public static func buildOptional(_ content: Content?) -> Content { content! }
    public static func buildEither(first: Content) -> Content { first }
    public static func buildEither(second: Content) -> Content { second }
    public static func buildLimitedAvailability(_ content: Content) -> Content { content }
}
