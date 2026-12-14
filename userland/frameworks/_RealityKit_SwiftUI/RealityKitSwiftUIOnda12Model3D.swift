// mOS — _RealityKit_SwiftUI, onda 12: Model3D, as fases de carga, o modelo resolvido e o Model3DAsset.
// O Model3D carrega o arquivo numa task e passa a fase (vazia, sucesso ou falha) ao conteúdo. O RealityFoundation do mOS
// não tem decodificador de USD nem de .reality: um arquivo que não existe falha com CocoaError(.fileReadNoSuchFile) e um
// que existe falha com CocoaError(.fileReadCorruptFile), como o carregador do RealityKit quando não consegue ler o
// arquivo. Sem o motor de renderização, o modelo resolvido ocupa o espaço e não desenha a entidade.
// Assinaturas do .swiftinterface do SDK (macOS 27.2). Ficam de fora os inits por Entity.ConfigurationCatalog, que não
// existe no RealityFoundation do mOS.
public import OpenSwiftUI
public import Foundation
public import Observation
@_spi(RealityKit) public import RealityFoundation
public import RealityKit

// MARK: - carga

/// o arquivo de um modelo: URL direta ou nome no pacote (com ou sem extensão)
internal enum _RKSUIFonte: @unchecked Sendable {
    case url(URL)
    case nome(String, Bundle?)
    case recurso(Model3DAsset)
}

internal func _rksuiURL(_ nome: String, _ pacote: Bundle?) throws -> URL {
    let b = pacote ?? Bundle.main
    let n = URL(fileURLWithPath: nome)
    let ext = n.pathExtension
    if !ext.isEmpty, let u = b.url(forResource: n.deletingPathExtension().lastPathComponent, withExtension: ext) { return u }
    for e in ["usdz", "reality", "usda", "usdc", "usd"] {
        if let u = b.url(forResource: nome, withExtension: e) { return u }
    }
    throw CocoaError(.fileReadNoSuchFile, userInfo: ["NSFilePath": nome])
}

/// a entidade de um arquivo de cena; sem decodificador de USD no mOS, todo arquivo existente falha como ilegível
@MainActor internal func _rksuiCarregar(_ url: URL) async throws -> Entity {
    guard FileManager.default.fileExists(atPath: url.path) else {
        throw CocoaError(.fileReadNoSuchFile, userInfo: ["NSURL": url, "NSFilePath": url.path])
    }
    throw CocoaError(.fileReadCorruptFile, userInfo: ["NSURL": url, "NSFilePath": url.path])
}

// MARK: - Model3DAsset

public class Model3DAsset {
    public struct EntityAnimation: Identifiable, Hashable {
        public let id: ObjectIdentifier
        internal let _rkRecurso: AnimationResource
        internal let _rkCaminho: String

        /// o caminho da animação no arquivo (o nome do recurso)
        public var path: String { _rkCaminho }

        public static func == (a: Model3DAsset.EntityAnimation, b: Model3DAsset.EntityAnimation) -> Bool { a.id == b.id }
        public typealias ID = ObjectIdentifier
        public func hash(into hasher: inout Hasher) { hasher.combine(id) }
    }

    internal let _rkEntidade: Entity
    internal let _rkRegistro = ObservationRegistrar()
    internal var _rkSelecionada: EntityAnimation?
    internal var _rkControlador: AnimationPlaybackController?

    @MainActor internal init(_entidade: Entity) { _rkEntidade = _entidade }

    /// o controlador da animação selecionada, depois que ela começa a tocar
    public var animationPlaybackController: AnimationPlaybackController? {
        _rkRegistro.access(self, keyPath: \.animationPlaybackController)
        return _rkControlador
    }

    public var availableAnimations: [Model3DAsset.EntityAnimation] {
        _rkRegistro.access(self, keyPath: \.availableAnimations)
        return MainActor.assumeIsolated {
            _rkEntidade.availableAnimations.map {
                EntityAnimation(id: ObjectIdentifier($0), _rkRecurso: $0, _rkCaminho: $0.name ?? "")
            }
        }
    }

    /// escolher uma animação a toca em laço na entidade do modelo; nil para a que estiver tocando
    public var selectedAnimation: Model3DAsset.EntityAnimation? {
        get {
            _rkRegistro.access(self, keyPath: \.selectedAnimation)
            return _rkSelecionada
        }
        set {
            _rkRegistro.withMutation(of: self, keyPath: \.selectedAnimation) {
                _rkSelecionada = newValue
                _rkRegistro.withMutation(of: self, keyPath: \.animationPlaybackController) {
                    MainActor.assumeIsolated {
                        _rkControlador?.stop()
                        _rkControlador = newValue.map { _rkEntidade.playAnimation($0._rkRecurso.repeat(), transitionDuration: 0, startsPaused: false) }
                    }
                }
            }
        }
    }

    public init(named name: String, in bundle: Bundle? = nil) async throws {
        let url = try _rksuiURL(name, bundle)
        _rkEntidade = try await _rksuiCarregar(url)
    }

    public init(url: URL) async throws {
        _rkEntidade = try await _rksuiCarregar(url)
    }

    @objc deinit {}
}

extension Model3DAsset: Observation.Observable {}

// MARK: - fases e o modelo resolvido

public enum Model3DPhase {
    case empty
    case success(ResolvedModel3D)
    case failure(any Error)

    public var model: ResolvedModel3D? {
        if case .success(let m) = self { return m }
        return nil
    }

    public var error: (any Error)? {
        if case .failure(let e) = self { return e }
        return nil
    }
}

/// o modelo carregado: a entidade do arquivo, desenhada pelo motor de renderização (que o mOS não tem)
@MainActor @preconcurrency public struct ResolvedModel3D: View {
    internal let _rkEntidade: Entity?
    internal var _rkRedimensiona = false

    public var body: some View {
        Color.clear
            .frame(width: _rkEntidade == nil || _rkRedimensiona ? nil : 0, height: _rkEntidade == nil || _rkRedimensiona ? nil : 0)
    }

    /// redimensiona o modelo para caber no espaço oferecido
    @MainActor @preconcurrency public func resizable(_ isResizable: Bool = true) -> ResolvedModel3D {
        var r = self
        r._rkRedimensiona = isResizable
        return r
    }
}

@MainActor @preconcurrency public struct Model3DPlaceholderContent<Model, Placeholder>: View where Model: View, Placeholder: View {
    internal let _rkFase: Model3DPhase
    internal let _rkModelo: (ResolvedModel3D) -> Model
    internal let _rkPlaceholder: () -> Placeholder

    public var body: some View {
        if let m = _rkFase.model {
            _rkModelo(m)
        } else {
            _rkPlaceholder()
        }
    }
}

// MARK: - Model3D

public struct Model3D<Content>: View, _RemoveGlobalActorIsolation where Content: View {
    internal let _rkFonte: _RKSUIFonte
    internal let _rkTransacao: Transaction
    internal let _rkConteudo: (Model3DPhase) -> Content
    @State internal var _rkFase: Model3DPhase = .empty

    nonisolated internal init(_fonte: _RKSUIFonte, transacao: Transaction, conteudo: @escaping (Model3DPhase) -> Content) {
        _rkFonte = _fonte
        _rkTransacao = transacao
        _rkConteudo = conteudo
    }

    @MainActor @preconcurrency public var body: some View {
        _rkConteudo(_rkFase)
            .task {
                guard case .empty = _rkFase else { return }
                let nova: Model3DPhase
                do {
                    switch _rkFonte {
                    case .url(let u): nova = .success(ResolvedModel3D(_rkEntidade: try await _rksuiCarregar(u)))
                    case .nome(let n, let b): nova = .success(ResolvedModel3D(_rkEntidade: try await _rksuiCarregar(_rksuiURL(n, b))))
                    case .recurso(let a): nova = .success(ResolvedModel3D(_rkEntidade: a._rkEntidade))
                    }
                } catch {
                    nova = .failure(error)
                }
                withTransaction(_rkTransacao) { _rkFase = nova }
            }
    }

    nonisolated public init(url: URL) where Content == ResolvedModel3D {
        self.init(_fonte: .url(url), transacao: Transaction()) { $0.model ?? ResolvedModel3D(_rkEntidade: nil) }
    }

    nonisolated public init<Model, Placeholder>(url: URL, @ViewBuilder content: @escaping (ResolvedModel3D) -> Model, @ViewBuilder placeholder: @escaping () -> Placeholder) where Content == Model3DPlaceholderContent<Model, Placeholder>, Model: View, Placeholder: View {
        self.init(_fonte: .url(url), transacao: Transaction()) {
            Model3DPlaceholderContent(_rkFase: $0, _rkModelo: content, _rkPlaceholder: placeholder)
        }
    }

    nonisolated public init(url: URL, transaction: Transaction = Transaction(), @ViewBuilder content: @escaping (Model3DPhase) -> Content) {
        self.init(_fonte: .url(url), transacao: transaction, conteudo: content)
    }

    nonisolated public init(named name: String, bundle: Bundle? = nil) where Content == ResolvedModel3D {
        self.init(_fonte: .nome(name, bundle), transacao: Transaction()) { $0.model ?? ResolvedModel3D(_rkEntidade: nil) }
    }

    nonisolated public init<Model, Placeholder>(named name: String, bundle: Bundle? = nil, @ViewBuilder content: @escaping (ResolvedModel3D) -> Model, @ViewBuilder placeholder: @escaping () -> Placeholder) where Content == Model3DPlaceholderContent<Model, Placeholder>, Model: View, Placeholder: View {
        self.init(_fonte: .nome(name, bundle), transacao: Transaction()) {
            Model3DPlaceholderContent(_rkFase: $0, _rkModelo: content, _rkPlaceholder: placeholder)
        }
    }

    nonisolated public init(named name: String, bundle: Bundle? = nil, transaction: Transaction = Transaction(), @ViewBuilder content: @escaping (Model3DPhase) -> Content) {
        self.init(_fonte: .nome(name, bundle), transacao: transaction, conteudo: content)
    }
}

extension Model3D {
    nonisolated public init<Model>(asset: Model3DAsset, @ViewBuilder content: @escaping (ResolvedModel3D) -> Model) where Content == Model3DPlaceholderContent<Model, EmptyView>, Model: View {
        self.init(_fonte: .recurso(asset), transacao: Transaction()) {
            Model3DPlaceholderContent(_rkFase: $0, _rkModelo: content, _rkPlaceholder: { EmptyView() })
        }
    }

    nonisolated public init(asset: Model3DAsset) where Content == ResolvedModel3D {
        self.init(_fonte: .recurso(asset), transacao: Transaction()) { $0.model ?? ResolvedModel3D(_rkEntidade: asset._rkEntidade) }
    }
}

extension ResolvedModel3D: Sendable {}
extension Model3DPlaceholderContent: @unchecked Sendable {}
