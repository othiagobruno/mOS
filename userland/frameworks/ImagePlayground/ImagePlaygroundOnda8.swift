// mOS — ImagePlayground.framework: estilos, conceitos, opções, o ImageCreator, a folha imagePlaygroundSheet e o
// ImagePlaygroundViewController.
//
// A geração de imagens do macOS roda no modelo do Apple Intelligence, que só existe em Mac com Apple silicon e com o
// recurso ligado. O mOS não tem esse modelo, e por isso faz o que o macOS faz num Mac sem suporte: o ambiente diz
// supportsImagePlayground == false, ImagePlaygroundViewController.isAvailable é false, o ImageCreator() lança
// ImageCreator.Error.notSupported e a folha, se o app a abrir mesmo assim, só mostra o aviso e termina pelo
// onCancellation. Os tipos de valor (estilos, conceitos, opções) são completos e guardam o que o app pede.
// Fora daqui: ImagePlaygroundConcept.drawing(_:) (o mOS não tem o PencilKit) e as variantes com
// onAdaptiveImageGlyphCreation (o AppKit do mOS não tem o NSAdaptiveImageGlyph).
public import Foundation
public import CoreGraphics
public import AppKit
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"

// MARK: - estilos

public struct ImagePlaygroundStyle: Codable, Equatable, Hashable, Identifiable, Sendable {
    public let id: String

    internal init(_id: String) { id = _id }

    public static let any = ImagePlaygroundStyle(_id: "any")
    public static let animation = ImagePlaygroundStyle(_id: "animation")
    public static let illustration = ImagePlaygroundStyle(_id: "illustration")
    public static let sketch = ImagePlaygroundStyle(_id: "sketch")
    public static let emoji = ImagePlaygroundStyle(_id: "emoji")
    public static let externalProvider = ImagePlaygroundStyle(_id: "externalProvider")

    /// os estilos de geração (o "any" e o provedor externo não são estilos de imagem)
    public static var all: [ImagePlaygroundStyle] { [.animation, .illustration, .sketch] }

    public typealias ID = String

    enum CodingKeys: String, CodingKey { case id }

    public static func == (a: ImagePlaygroundStyle, b: ImagePlaygroundStyle) -> Bool { a.id == b.id }
    public func hash(into hasher: inout Hasher) { hasher.combine(id) }

    public func encode(to encoder: any Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(id, forKey: .id)
    }

    public init(from decoder: any Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        id = try c.decode(String.self, forKey: .id)
    }
}

// MARK: - conceitos

public struct ImagePlaygroundConcept {
    internal enum _Tipo {
        case texto(String)
        case extraido(String, String?)
        case imagem(CGImage)
        case arquivo(URL)
    }

    internal let _tipo: _Tipo

    public static func text(_ text: String) -> ImagePlaygroundConcept { ImagePlaygroundConcept(_tipo: .texto(text)) }

    public static func extracted(from text: String, title: String? = nil) -> ImagePlaygroundConcept {
        ImagePlaygroundConcept(_tipo: .extraido(text, title))
    }

    public static func image(_ image: CGImage) -> ImagePlaygroundConcept { ImagePlaygroundConcept(_tipo: .imagem(image)) }

    /// nil quando o arquivo não existe ou não é um arquivo local legível
    public static func image(_ url: URL) -> ImagePlaygroundConcept? {
        guard url.isFileURL, FileManager.default.isReadableFile(atPath: url.path) else { return nil }
        return ImagePlaygroundConcept(_tipo: .arquivo(url))
    }

    @usableFromInline
    internal static func extracted(from text: String) -> ImagePlaygroundConcept { extracted(from: text, title: nil) }
}

// MARK: - opções

public enum ImagePlaygroundPersonalizationPolicy: Int {
    case automatic
    case enabled
    case disabled
}

public struct ImagePlaygroundOptions: Equatable, Sendable {
    public var creationStrategy: ImagePlaygroundOptions.CreationStrategy
    public var creationVariety: ImagePlaygroundOptions.CreationVariety
    public var personalization: ImagePlaygroundOptions.Personalization
    public var sizeSpecification: ImagePlaygroundOptions.SizeSpecification

    public init() {
        creationStrategy = .automatic
        creationVariety = .automatic
        personalization = .automatic
        sizeSpecification = .closest(to: CGSize(width: 1024, height: 1024))
    }

    public static func == (a: ImagePlaygroundOptions, b: ImagePlaygroundOptions) -> Bool {
        a.creationStrategy == b.creationStrategy && a.creationVariety == b.creationVariety
            && a.personalization == b.personalization && a.sizeSpecification == b.sizeSpecification
    }
}

extension ImagePlaygroundOptions {
    public struct SizeSpecification: Hashable, Sendable {
        internal let _largura: Double
        internal let _altura: Double

        /// o tamanho pedido; o gerador escolhe o formato suportado mais próximo
        public static func closest(to size: CGSize) -> ImagePlaygroundOptions.SizeSpecification {
            SizeSpecification(_largura: Double(max(size.width, 1)), _altura: Double(max(size.height, 1)))
        }
    }

    public enum Personalization: Int, Sendable {
        case automatic
        case enabled
        case disabled
    }

    public enum CreationVariety: Int, Sendable {
        case automatic
        case high
        case low
    }

    public enum CreationStrategy: Int, Codable, Sendable {
        case automatic
        case editExisting
        case generateNew
    }
}

// MARK: - ImageCreator

final public class ImageCreator: Sendable {
    public struct CreatedImage {
        public let cgImage: CGImage
    }

    public enum Error: Hashable, CaseIterable {
        case notSupported
        case unavailable
        case creationCancelled
        case faceInImageTooSmall
        case unsupportedLanguage
        case unsupportedInputImage
        case backgroundCreationForbidden
        case creationFailed
        case conceptsRequirePersonIdentity
    }

    final public let availableStyles: [ImagePlaygroundStyle]

    /// sem o modelo de geração do Apple Intelligence o aparelho não tem suporte
    public init() async throws {
        availableStyles = []
        throw ImageCreator.Error.notSupported
    }

    final public func images(for concepts: [ImagePlaygroundConcept], style: ImagePlaygroundStyle,
                             limit: Int) -> some AsyncSequence<ImageCreator.CreatedImage, any Swift.Error> {
        images(for: concepts, style: style, options: ImagePlaygroundOptions(), limit: limit)
    }

    /// a forma antiga, com a política de personalização em vez das opções
    final public func images(for concepts: [ImagePlaygroundConcept], style: ImagePlaygroundStyle,
                             personalizationPolicy: ImagePlaygroundPersonalizationPolicy,
                             limit: Int) -> some AsyncSequence<ImageCreator.CreatedImage, any Swift.Error> {
        var o = ImagePlaygroundOptions()
        o.personalization = ImagePlaygroundOptions.Personalization(rawValue: personalizationPolicy.rawValue) ?? .automatic
        return images(for: concepts, style: style, options: o, limit: limit)
    }

    final public func images(for concepts: [ImagePlaygroundConcept], style: ImagePlaygroundStyle,
                             options: ImagePlaygroundOptions,
                             limit: Int) -> some AsyncSequence<ImageCreator.CreatedImage, any Swift.Error> {
        _MOSSequenciaDeImagens(erro: availableStyles.contains(style) ? .unavailable : .notSupported)
    }
}

/// a sequência que termina com o erro: não há modelo que gere imagem
internal struct _MOSSequenciaDeImagens: AsyncSequence {
    typealias Element = ImageCreator.CreatedImage
    let erro: ImageCreator.Error

    struct AsyncIterator: AsyncIteratorProtocol {
        var erro: ImageCreator.Error?
        mutating func next() async throws -> ImageCreator.CreatedImage? {
            if let e = erro {
                erro = nil
                throw e
            }
            return nil
        }
    }

    func makeAsyncIterator() -> AsyncIterator { AsyncIterator(erro: erro) }
}

extension ImageCreator.Error: LocalizedError {
    public var errorDescription: String? {
        switch self {
        case .notSupported: return "O Image Playground não é suportado neste dispositivo."
        case .unavailable: return "O Image Playground não está disponível agora."
        case .creationCancelled: return "A criação da imagem foi cancelada."
        case .faceInImageTooSmall: return "O rosto na imagem é pequeno demais."
        case .unsupportedLanguage: return "O idioma do texto não é suportado."
        case .unsupportedInputImage: return "A imagem de entrada não é suportada."
        case .backgroundCreationForbidden: return "As imagens só podem ser criadas com o app em primeiro plano."
        case .creationFailed: return "Não foi possível criar a imagem."
        case .conceptsRequirePersonIdentity: return "Os conceitos pedem a identidade de uma pessoa."
        }
    }
}

extension ImageCreator.Error: CustomNSError {
    public static var errorDomain: String { "ImagePlayground.ImageCreator.Error" }

    public var errorCode: Int { ImageCreator.Error.allCases.firstIndex(of: self) ?? 0 }

    public var errorUserInfo: [String: Any] {
        // as chaves como String: no Foundation do mOS NSLocalizedDescriptionKey chega como NSString
        var info: [String: Any] = [:]
        if let d = errorDescription { info["NSLocalizedDescription"] = d }
        return info
    }
}

// MARK: - ambiente e modificadores

internal struct _MOSChaveDosEstilos: EnvironmentKey {
    static let defaultValue: [ImagePlaygroundStyle] = ImagePlaygroundStyle.all
}
internal struct _MOSChaveDoEstilo: EnvironmentKey {
    static let defaultValue: ImagePlaygroundStyle = .any
}
internal struct _MOSChaveDaPersonalizacao: EnvironmentKey {
    static let defaultValue: ImagePlaygroundPersonalizationPolicy = .automatic
}
internal struct _MOSChaveDasOpcoes: EnvironmentKey {
    static let defaultValue = ImagePlaygroundOptions()
}

extension EnvironmentValues {
    public var imagePlaygroundAllowedGenerationStyles: [ImagePlaygroundStyle] {
        get { self[_MOSChaveDosEstilos.self] }
    }
    public var imagePlaygroundSelectedGenerationStyle: ImagePlaygroundStyle {
        get { self[_MOSChaveDoEstilo.self] }
    }
    public var imagePlaygroundPersonalizationPolicy: ImagePlaygroundPersonalizationPolicy {
        get { self[_MOSChaveDaPersonalizacao.self] }
    }
    public var imagePlaygroundOptions: ImagePlaygroundOptions {
        get { self[_MOSChaveDasOpcoes.self] }
    }
    /// sem o modelo de geração não há Image Playground
    public var supportsImagePlayground: Bool { false }

    internal var _mosEstilos: [ImagePlaygroundStyle] {
        get { self[_MOSChaveDosEstilos.self] }
        set { self[_MOSChaveDosEstilos.self] = newValue }
    }
    internal var _mosEstilo: ImagePlaygroundStyle {
        get { self[_MOSChaveDoEstilo.self] }
        set { self[_MOSChaveDoEstilo.self] = newValue }
    }
    internal var _mosPersonalizacao: ImagePlaygroundPersonalizationPolicy {
        get { self[_MOSChaveDaPersonalizacao.self] }
        set { self[_MOSChaveDaPersonalizacao.self] = newValue }
    }
    internal var _mosOpcoes: ImagePlaygroundOptions {
        get { self[_MOSChaveDasOpcoes.self] }
        set { self[_MOSChaveDasOpcoes.self] = newValue }
    }
}

extension View {
    @MainActor @preconcurrency
    public func imagePlaygroundSheet(isPresented: Binding<Bool>, concepts: [ImagePlaygroundConcept] = [],
                                     sourceImage: Image? = nil, onCompletion: @escaping (URL) -> Void,
                                     onCancellation: (() -> Void)? = nil) -> some View {
        modifier(_MOSFolhaDoPlayground(aberta: isPresented, aoCancelar: onCancellation))
    }

    @MainActor @preconcurrency
    public func imagePlaygroundSheet(isPresented: Binding<Bool>, concepts: [ImagePlaygroundConcept] = [],
                                     sourceImageURL: URL, onCompletion: @escaping (_ url: URL) -> Void,
                                     onCancellation: (() -> Void)? = nil) -> some View {
        modifier(_MOSFolhaDoPlayground(aberta: isPresented, aoCancelar: onCancellation))
    }

    @MainActor @preconcurrency
    public func imagePlaygroundSheet(isPresented: Binding<Bool>, concept: String, sourceImageURL: URL,
                                     onCompletion: @escaping (_ url: URL) -> Void,
                                     onCancellation: (() -> Void)? = nil) -> some View {
        modifier(_MOSFolhaDoPlayground(aberta: isPresented, aoCancelar: onCancellation))
    }

    @MainActor @preconcurrency
    public func imagePlaygroundSheet(isPresented: Binding<Bool>, concept: String, sourceImage: Image? = nil,
                                     onCompletion: @escaping (_ url: URL) -> Void,
                                     onCancellation: (() -> Void)? = nil) -> some View {
        modifier(_MOSFolhaDoPlayground(aberta: isPresented, aoCancelar: onCancellation))
    }

    nonisolated public func imagePlaygroundGenerationStyle(_ style: ImagePlaygroundStyle,
                                                           in allowedStyles: [ImagePlaygroundStyle] = ImagePlaygroundStyle.all) -> some View {
        environment(\._mosEstilo, style).environment(\._mosEstilos, allowedStyles)
    }

    nonisolated public func imagePlaygroundOptions(_ options: ImagePlaygroundOptions = ImagePlaygroundOptions()) -> some View {
        environment(\._mosOpcoes, options)
    }

    nonisolated public func imagePlaygroundPersonalizationPolicy(_ policy: ImagePlaygroundPersonalizationPolicy = .automatic) -> some View {
        environment(\._mosPersonalizacao, policy)
    }
}

/// a folha num aparelho sem suporte: o aviso e um botão que fecha e chama o onCancellation (nenhuma imagem é criada,
/// então o onCompletion nunca é chamado)
internal struct _MOSFolhaDoPlayground: ViewModifier {
    let aberta: Binding<Bool>
    let aoCancelar: (() -> Void)?

    func body(content: Content) -> some View {
        content.sheet(isPresented: aberta, onDismiss: { aoCancelar?() }) {
            VStack(spacing: 12) {
                Image(systemName: "apple.image.playground")
                    .font(.system(size: 36))
                Text("Image Playground indisponível").font(.headline)
                Text("Este dispositivo não tem suporte à criação de imagens.")
                    .foregroundStyle(.secondary)
                    .multilineTextAlignment(.center)
                Button("OK") { aberta.wrappedValue = false }
                    .keyboardShortcut(.defaultAction)
            }
            .padding(24)
            .frame(minWidth: 320)
        }
    }
}

// MARK: - ImagePlaygroundViewController

@objc @available(macOS 15.1, *)
@MainActor @preconcurrency
public class ImagePlaygroundViewController: NSViewController {
    @MainActor @preconcurrency public var allowedGenerationStyles: [ImagePlaygroundStyle] = ImagePlaygroundStyle.all
    @MainActor @preconcurrency public var selectedGenerationStyle: ImagePlaygroundStyle = .any
    @MainActor @preconcurrency public var options = ImagePlaygroundOptions()
    @MainActor @preconcurrency public var personalizationPolicy: ImagePlaygroundPersonalizationPolicy = .automatic
    @objc @MainActor @preconcurrency public var sourceImage: NSImage?
    @objc @MainActor @preconcurrency weak public var delegate: (any ImagePlaygroundViewController.Delegate)?
    @MainActor @preconcurrency public var concepts: [ImagePlaygroundConcept] = []

    @MainActor @preconcurrency @objc convenience dynamic public init() {
        self.init(nibName: nil, bundle: nil)
    }

    @MainActor @preconcurrency @objc override internal init(nibName: String?, bundle: Bundle?) {
        super.init(nibName: nibName, bundle: bundle)
    }

    @MainActor @preconcurrency @objc override internal init?(coder: NSCoder) {
        super.init(coder: coder)
    }

    @MainActor @preconcurrency @objc override dynamic public func viewDidLoad() {
        super.viewDidLoad()
        title = "Image Playground"
    }

    /// num aparelho sem suporte o controlador não tem o que gerar: avisa o delegate que a sessão foi cancelada
    @MainActor @preconcurrency @objc override dynamic public func viewWillAppear() {
        super.viewWillAppear()
        if !ImagePlaygroundViewController.isAvailable {
            DispatchQueue.main.async { [weak self] in
                guard let self else { return }
                self.delegate?.imagePlaygroundViewControllerDidCancel?(self)
            }
        }
    }

    @MainActor @preconcurrency @objc override dynamic public func viewDidDisappear() {
        super.viewDidDisappear()
    }
}

extension ImagePlaygroundViewController {
    /// sem o modelo de geração do Apple Intelligence
    @objc(available) nonisolated dynamic public class var isAvailable: Bool { false }
}

extension ImagePlaygroundViewController {
    @objc(ImageGenerationViewControllerDelegate) public protocol Delegate: NSObjectProtocol {
        @objc @MainActor func imagePlaygroundViewController(_ imagePlaygroundViewController: ImagePlaygroundViewController,
                                                            didCreateImageAt imageURL: URL)
        @MainActor @objc optional func imagePlaygroundViewControllerDidCancel(_ imagePlaygroundViewController: ImagePlaygroundViewController)
    }
}

extension ImagePlaygroundViewController: @unchecked Sendable {}
