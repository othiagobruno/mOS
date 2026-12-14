// mOS — _StoreKit_SwiftUI: ProductView, StoreView, os estilos de produto e os botões da loja.
//
// A ProductView carrega o produto pelo StoreKit (ou usa o que o app passou), pergunta pelo direito atual e monta a
// ProductViewStyleConfiguration para o estilo do ambiente; o botão de compra usa o PurchaseAction do ambiente. Sem
// loja (ver StoreKitSwiftUIOnda8Tarefas.swift) o estado termina em .failure, e os estilos mostram o ícone
// substituto e a mensagem de que a App Store não respondeu. A StoreView faz o mesmo para uma lista.
public import Foundation
public import OpenSwiftUI
public import StoreKit

// MARK: - ícone

public enum ProductIconPhase {
    case success(Image)
    case failure(any Error)
    case unavailable
    case loading
}

extension ProductIconPhase {
    public var promotionalIcon: Image? {
        if case .success(let i) = self { return i }
        return nil
    }

    public var error: (any Error)? {
        if case .failure(let e) = self { return e }
        return nil
    }
}

@MainActor @preconcurrency
public struct AutomaticProductPlaceholderIcon: View {
    nonisolated internal init() {}

    @MainActor @preconcurrency
    public var body: some View {
        RoundedRectangle(cornerRadius: 10)
            .fill(Color.gray.opacity(0.25))
            .overlay(Image(systemName: "bag").foregroundStyle(.secondary))
            .frame(width: 48, height: 48)
    }
}

extension AutomaticProductPlaceholderIcon: Sendable {}

// MARK: - ambiente

internal struct _MOSChaveDoEstiloDeProduto: EnvironmentKey {
    static let defaultValue: _MOSEstiloDeProdutoApagado = _MOSEstiloDeProdutoApagado(AutomaticProductViewStyle())
}
internal struct _MOSChaveDaDescricao: EnvironmentKey {
    static let defaultValue: Visibility = .automatic
}
internal struct _MOSChaveDaBordaDoIcone: EnvironmentKey {
    static let defaultValue = false
}
internal struct _MOSChaveDosBotoesDaLoja: EnvironmentKey {
    static let defaultValue: [Int: Visibility] = [:]
}

extension EnvironmentValues {
    internal var _mosEstiloDeProduto: _MOSEstiloDeProdutoApagado {
        get { self[_MOSChaveDoEstiloDeProduto.self] }
        set { self[_MOSChaveDoEstiloDeProduto.self] = newValue }
    }
    internal var _mosDescricao: Visibility {
        get { self[_MOSChaveDaDescricao.self] }
        set { self[_MOSChaveDaDescricao.self] = newValue }
    }
    internal var _mosBordaDoIcone: Bool {
        get { self[_MOSChaveDaBordaDoIcone.self] }
        set { self[_MOSChaveDaBordaDoIcone.self] = newValue }
    }
    internal var _mosBotoesDaLoja: [Int: Visibility] {
        get { self[_MOSChaveDosBotoesDaLoja.self] }
        set { self[_MOSChaveDosBotoesDaLoja.self] = newValue }
    }
}

/// o estilo de produto sem o tipo (o ambiente guarda um só)
internal struct _MOSEstiloDeProdutoApagado: @unchecked Sendable {
    let corpo: @MainActor (ProductViewStyleConfiguration) -> AnyView
    nonisolated init<S: ProductViewStyle>(_ s: S) {
        corpo = { AnyView(s.makeBody(configuration: $0)) }
    }
}

// MARK: - estilos

@preconcurrency @MainActor
public protocol ProductViewStyle {
    typealias Configuration = ProductViewStyleConfiguration
    associatedtype Body: View
    @ViewBuilder @MainActor @preconcurrency func makeBody(configuration: Self.Configuration) -> Self.Body
}

public struct ProductViewStyleConfiguration {
    @MainActor @preconcurrency
    public struct Icon: View {
        internal let _icone: AnyView

        @MainActor @preconcurrency
        public var body: some View { _icone }
    }

    public let state: Product.TaskState
    public let icon: ProductViewStyleConfiguration.Icon
    public let hasCurrentEntitlement: Bool
    public let descriptionVisibility: Visibility
    internal let _compra: @MainActor () -> Void

    public var product: Product? { state.product }

    /// a compra pelo PurchaseAction do ambiente da view
    public func purchase() {
        MainActor.assumeIsolated { _compra() }
    }
}

extension ProductViewStyleConfiguration.Icon: Sendable {}

extension View {
    nonisolated public func productViewStyle(_ style: some ProductViewStyle) -> some View {
        environment(\._mosEstiloDeProduto, _MOSEstiloDeProdutoApagado(style))
    }

    /// a borda do ícone de produto (a moldura arredondada do ícone de app)
    nonisolated public func productIconBorder() -> some View {
        environment(\._mosBordaDoIcone, true)
    }

    @usableFromInline
    nonisolated internal func _productDescriptionHidden(_ hidden: Bool = true) -> some View {
        environment(\._mosDescricao, hidden ? .hidden : .automatic)
    }

    @usableFromInline
    nonisolated internal func _productDescription(_ visibility: Visibility) -> some View {
        environment(\._mosDescricao, visibility)
    }

    @_alwaysEmitIntoClient
    nonisolated public func productDescription(_ visibility: Visibility) -> some View {
        if #available(iOS 17.4, macOS 14.4, tvOS 17.4, watchOS 10.4, visionOS 1.1, *) {
            return _productDescription(visibility)
        }
        return _productDescriptionHidden(visibility == .hidden)
    }
}

/// o desenho comum dos estilos: ícone, nome, descrição e o botão de compra (ou o estado da carga)
internal struct _MOSCartaoDeProduto: View {
    enum Tamanho { case compacto, normal, grande }
    let configuracao: ProductViewStyleConfiguration
    let tamanho: Tamanho

    var lado: CGFloat {
        switch tamanho {
        case .compacto: return 32
        case .normal: return 48
        case .grande: return 96
        }
    }

    var mostraDescricao: Bool {
        switch configuracao.descriptionVisibility {
        case .hidden: return false
        case .visible: return true
        default: return tamanho != .compacto
        }
    }

    var icone: some View {
        configuracao.icon.frame(width: lado, height: lado).clipShape(RoundedRectangle(cornerRadius: lado * 0.22))
    }

    @ViewBuilder var texto: some View {
        switch configuracao.state {
        case .loading:
            ProgressView()
        case .unavailable:
            Text("Produto indisponível").foregroundStyle(.secondary)
        case .failure(let e):
            Text(e.localizedDescription).foregroundStyle(.secondary)
        case .success(let p):
            VStack(alignment: tamanho == .grande ? .center : .leading, spacing: 2) {
                Text(p.displayName).font(tamanho == .grande ? .title3 : .headline)
                if mostraDescricao, !p.description.isEmpty {
                    Text(p.description).font(.subheadline).foregroundStyle(.secondary)
                }
            }
        }
    }

    @ViewBuilder var botao: some View {
        if let p = configuracao.product {
            Button(configuracao.hasCurrentEntitlement ? "Comprado" : p.displayPrice) { configuracao.purchase() }
                .buttonStyle(.borderedProminent)
                .disabled(configuracao.hasCurrentEntitlement)
        }
    }

    var body: some View {
        if tamanho == .grande {
            VStack(spacing: 10) { icone; texto; botao }
        } else {
            HStack(spacing: 10) {
                icone
                texto
                Spacer(minLength: 8)
                botao
            }
        }
    }
}

@MainActor @preconcurrency
public struct AutomaticProductViewStyle: ProductViewStyle {
    nonisolated public init() {}
    @MainActor @preconcurrency
    public func makeBody(configuration: AutomaticProductViewStyle.Configuration) -> some View {
        _MOSCartaoDeProduto(configuracao: configuration, tamanho: .normal)
    }
}

extension ProductViewStyle where Self == AutomaticProductViewStyle {
    @MainActor @preconcurrency public static var automatic: AutomaticProductViewStyle { AutomaticProductViewStyle() }
}

@MainActor @preconcurrency
public struct CompactProductViewStyle: ProductViewStyle {
    nonisolated public init() {}
    @MainActor @preconcurrency
    public func makeBody(configuration: CompactProductViewStyle.Configuration) -> some View {
        _MOSCartaoDeProduto(configuracao: configuration, tamanho: .compacto)
    }
}

extension ProductViewStyle where Self == CompactProductViewStyle {
    @MainActor @preconcurrency public static var compact: CompactProductViewStyle { CompactProductViewStyle() }
}

@MainActor @preconcurrency
public struct RegularProductViewStyle: ProductViewStyle {
    nonisolated public init() {}
    @MainActor @preconcurrency
    public func makeBody(configuration: RegularProductViewStyle.Configuration) -> some View {
        _MOSCartaoDeProduto(configuracao: configuration, tamanho: .normal)
    }
}

extension ProductViewStyle where Self == RegularProductViewStyle {
    @MainActor @preconcurrency public static var regular: RegularProductViewStyle { RegularProductViewStyle() }
}

@MainActor @preconcurrency
public struct LargeProductViewStyle: ProductViewStyle {
    nonisolated public init() {}
    @MainActor @preconcurrency
    public func makeBody(configuration: LargeProductViewStyle.Configuration) -> some View {
        _MOSCartaoDeProduto(configuracao: configuration, tamanho: .grande)
    }
}

extension ProductViewStyle where Self == LargeProductViewStyle {
    @MainActor @preconcurrency public static var large: LargeProductViewStyle { LargeProductViewStyle() }
}

extension AutomaticProductViewStyle: Sendable {}
extension CompactProductViewStyle: Sendable {}
extension RegularProductViewStyle: Sendable {}
extension LargeProductViewStyle: Sendable {}

// MARK: - ProductView

/// de onde vem o produto da view
internal enum _MOSFonteDoProduto {
    case id(Product.ID)
    case produto(Product)
}

/// o miolo da ProductView: carrega o produto e o direito e entrega a configuração ao estilo do ambiente
@MainActor
internal struct _MOSCorpoDoProduto: View {
    let fonte: _MOSFonteDoProduto
    let icone: (ProductIconPhase, Product?) -> AnyView
    let substituto: AnyView
    @State var estado: Product.TaskState = .loading
    @State var temDireito = false
    @Environment(\._mosEstiloDeProduto) var estilo
    @Environment(\._mosDescricao) var descricao
    @Environment(\._mosBordaDoIcone) var borda
    @Environment(\.purchase) var compra

    var chave: String {
        switch fonte {
        case .id(let i): return i
        case .produto(let p): return p.id
        }
    }

    var iconeAtual: AnyView {
        switch estado {
        case .loading: return substituto
        case .unavailable, .failure: return substituto
        case .success(let p):
            // a imagem promocional vem da App Store; sem ela a fase é .unavailable
            let v = icone(.unavailable, p)
            return borda ? AnyView(v.overlay(RoundedRectangle(cornerRadius: 10).stroke(Color.gray.opacity(0.4)))) : v
        }
    }

    var body: some View {
        let compra = self.compra
        let produto = estado.product
        let cfg = ProductViewStyleConfiguration(
            state: estado, icon: .init(_icone: iconeAtual), hasCurrentEntitlement: temDireito,
            descriptionVisibility: descricao,
            _compra: {
                guard let produto else { return }
                Task { @MainActor in _ = try? await compra(produto) }
            })
        return estilo.corpo(cfg)
            .task(id: chave) {
                switch fonte {
                case .id(let i): estado = await _MOSCarga.produto(i)
                case .produto(let p): estado = .success(p)
                }
                if let p = estado.product, case .verified = await StoreKit.Transaction.currentEntitlement(for: p.id) {
                    temDireito = true
                }
            }
    }
}

@MainActor @preconcurrency
public struct ProductView<Icon, PlaceholderIcon>: View where Icon: View, PlaceholderIcon: View {
    internal let _fonte: _MOSFonteDoProduto?
    internal let _configuracao: ProductViewStyleConfiguration?
    internal let _icone: (ProductIconPhase, Product?) -> AnyView
    internal let _substituto: AnyView

    nonisolated internal init(_fonte: _MOSFonteDoProduto, icone: @escaping (ProductIconPhase, Product?) -> AnyView,
                              substituto: AnyView) {
        self._fonte = _fonte
        _configuracao = nil
        _icone = icone
        _substituto = substituto
    }

    nonisolated public init(id productID: Product.ID, @ViewBuilder icon: @escaping (ProductIconPhase) -> Icon,
                            @ViewBuilder placeholderIcon: () -> PlaceholderIcon) {
        self.init(_fonte: .id(productID), icone: { f, _ in AnyView(icon(f)) }, substituto: AnyView(placeholderIcon()))
    }

    nonisolated public init(id productID: Product.ID, prefersPromotionalIcon: Bool = false,
                            @ViewBuilder icon: () -> Icon, @ViewBuilder placeholderIcon: () -> PlaceholderIcon) {
        let i = AnyView(icon())
        self.init(_fonte: .id(productID), icone: { _, _ in i }, substituto: AnyView(placeholderIcon()))
    }

    nonisolated public init(id productID: Product.ID, prefersPromotionalIcon: Bool = false,
                            @ViewBuilder icon: () -> Icon) where PlaceholderIcon == AutomaticProductPlaceholderIcon {
        let i = AnyView(icon())
        self.init(_fonte: .id(productID), icone: { _, _ in i }, substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(id productID: Product.ID, prefersPromotionalIcon: Bool = false)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(_fonte: .id(productID), icone: { _, _ in AnyView(AutomaticProductPlaceholderIcon()) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(_ product: Product, @ViewBuilder icon: @escaping (ProductIconPhase) -> Icon)
        where PlaceholderIcon == EmptyView {
        self.init(_fonte: .produto(product), icone: { f, _ in AnyView(icon(f)) }, substituto: AnyView(icon(.loading)))
    }

    nonisolated public init(_ product: Product, prefersPromotionalIcon: Bool = false, @ViewBuilder icon: () -> Icon)
        where PlaceholderIcon == EmptyView {
        let i = AnyView(icon())
        self.init(_fonte: .produto(product), icone: { _, _ in i }, substituto: i)
    }

    nonisolated public init(_ product: Product, prefersPromotionalIcon: Bool = true)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(_fonte: .produto(product), icone: { _, _ in AnyView(AutomaticProductPlaceholderIcon()) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    /// a view padrão de uma configuração (para um estilo próprio que só muda parte do desenho)
    nonisolated public init(_ configuration: ProductViewStyleConfiguration)
        where Icon == ProductViewStyleConfiguration.Icon, PlaceholderIcon == ProductViewStyleConfiguration.Icon {
        _fonte = nil
        _configuracao = configuration
        _icone = { _, _ in AnyView(configuration.icon) }
        _substituto = AnyView(configuration.icon)
    }

    @MainActor @preconcurrency
    public var body: some View {
        if let c = _configuracao {
            _MOSCartaoDeProduto(configuracao: c, tamanho: .normal)
        } else if let f = _fonte {
            _MOSCorpoDoProduto(fonte: f, icone: _icone, substituto: _substituto)
        }
    }
}

extension ProductView: @unchecked Sendable {}

// MARK: - StoreView

@MainActor @preconcurrency
public struct StoreView<Icon, PlaceholderIcon>: View where Icon: View, PlaceholderIcon: View {
    internal let _ids: [Product.ID]?
    internal let _produtos: [Product]?
    internal let _icone: (Product, ProductIconPhase) -> AnyView
    internal let _substituto: AnyView
    @State internal var _estado: Product.CollectionTaskState = .loading
    @Environment(\._mosBotoesDaLoja) internal var _botoes

    nonisolated internal init(ids: [Product.ID]?, produtos: [Product]?,
                              icone: @escaping (Product, ProductIconPhase) -> AnyView, substituto: AnyView) {
        _ids = ids
        _produtos = produtos
        _icone = icone
        _substituto = substituto
    }

    nonisolated public init(ids productIDs: some Collection<Product.ID>,
                            @ViewBuilder icon: @escaping (Product, ProductIconPhase) -> Icon,
                            @ViewBuilder placeholderIcon: () -> PlaceholderIcon) {
        self.init(ids: Array(productIDs), produtos: nil, icone: { AnyView(icon($0, $1)) },
                  substituto: AnyView(placeholderIcon()))
    }

    nonisolated public init(ids productIDs: some Collection<Product.ID>, prefersPromotionalIcon: Bool = false,
                            @ViewBuilder icon: @escaping (Product) -> Icon,
                            @ViewBuilder placeholderIcon: () -> PlaceholderIcon) {
        self.init(ids: Array(productIDs), produtos: nil, icone: { p, _ in AnyView(icon(p)) },
                  substituto: AnyView(placeholderIcon()))
    }

    nonisolated public init(ids productIDs: some Collection<Product.ID>, prefersPromotionalIcon: Bool = false,
                            @ViewBuilder icon: @escaping (Product) -> Icon)
        where PlaceholderIcon == AutomaticProductPlaceholderIcon {
        self.init(ids: Array(productIDs), produtos: nil, icone: { p, _ in AnyView(icon(p)) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(products: some Collection<Product>,
                            @ViewBuilder icon: @escaping (Product, ProductIconPhase) -> Icon)
        where PlaceholderIcon == EmptyView {
        self.init(ids: nil, produtos: Array(products), icone: { AnyView(icon($0, $1)) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(products: some Collection<Product>, prefersPromotionalIcon: Bool = false,
                            @ViewBuilder icon: @escaping (Product) -> Icon) where PlaceholderIcon == EmptyView {
        self.init(ids: nil, produtos: Array(products), icone: { p, _ in AnyView(icon(p)) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(ids productIDs: some Collection<Product.ID>, prefersPromotionalIcon: Bool = false)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(ids: Array(productIDs), produtos: nil, icone: { _, _ in AnyView(AutomaticProductPlaceholderIcon()) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(products: some Collection<Product>, prefersPromotionalIcon: Bool = false)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(ids: nil, produtos: Array(products), icone: { _, _ in AnyView(AutomaticProductPlaceholderIcon()) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    @MainActor @preconcurrency
    public var body: some View {
        VStack(spacing: 0) {
            switch _estado {
            case .loading:
                ProgressView().frame(maxWidth: .infinity, maxHeight: .infinity)
            case .failure(let e):
                VStack(spacing: 8) {
                    _substituto
                    Text(e.localizedDescription).foregroundStyle(.secondary)
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity)
            case .success(let lista, _):
                ScrollView {
                    VStack(spacing: 12) {
                        ForEach(lista, id: \.id) { p in
                            let icone = _icone
                            ProductView(p) { icone(p, .unavailable) }
                        }
                    }
                    .padding(16)
                }
            }
            _MOSBarraDaLoja(botoes: _botoes)
        }
        .task {
            if let p = _produtos {
                _estado = .success(p, unavailable: [])
            } else {
                _estado = await _MOSCarga.produtos(_ids ?? [])
            }
        }
    }
}

extension StoreView: @unchecked Sendable {}

// MARK: - botões da loja

public struct StoreButtonKind {
    internal let _n: Int
    public static var restorePurchases: StoreButtonKind { StoreButtonKind(_n: 0) }
    public static var cancellation: StoreButtonKind { StoreButtonKind(_n: 1) }
    public static var redeemCode: StoreButtonKind { StoreButtonKind(_n: 2) }
    public static var signIn: StoreButtonKind { StoreButtonKind(_n: 3) }
    public static var policies: StoreButtonKind { StoreButtonKind(_n: 4) }
}

extension View {
    nonisolated public func storeButton(_ visibility: Visibility, for buttonKinds: StoreButtonKind...) -> some View {
        transformEnvironment(\._mosBotoesDaLoja) { d in
            for k in buttonKinds { d[k._n] = visibility }
        }
    }
}

/// os botões auxiliares da loja: restaurar compras (AppStore.sync) e resgatar código; o automático no macOS mostra
/// o de restaurar
internal struct _MOSBarraDaLoja: View {
    let botoes: [Int: Visibility]
    @State var resgate = false
    @State var aviso: String?

    func visivel(_ k: StoreButtonKind, padrao: Bool) -> Bool {
        switch botoes[k._n] ?? .automatic {
        case .visible: return true
        case .hidden: return false
        default: return padrao
        }
    }

    var body: some View {
        HStack(spacing: 12) {
            if visivel(.restorePurchases, padrao: true) {
                Button("Restaurar compras") {
                    Task { @MainActor in
                        do { try await AppStore.sync() } catch { aviso = error.localizedDescription }
                    }
                }
            }
            if visivel(.redeemCode, padrao: false) {
                Button("Resgatar código") { resgate = true }
            }
            if let aviso {
                Text(aviso).font(.caption).foregroundStyle(.secondary)
            }
        }
        .padding(8)
        .offerCodeRedemption(isPresented: $resgate) { r in
            if case .failure(let e) = r { aviso = e.localizedDescription }
        }
    }
}
