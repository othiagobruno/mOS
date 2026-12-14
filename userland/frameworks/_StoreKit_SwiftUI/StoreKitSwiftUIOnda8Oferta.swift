// mOS — _StoreKit_SwiftUI: SubscriptionOfferView (a oferta de uma assinatura num cartão), a configuração e os
// estilos dela, o botão de detalhes e a ação de detalhes.
//
// A view carrega a assinatura (pelo id, pelo produto dado ou pelo grupo), pede o status do grupo e escolhe a
// assinatura visível: a do grupo na relação pedida (atual, upgrade, downgrade, crossgrade) com a assinatura
// atual. Sem loja (StoreKitSwiftUIOnda8Tarefas.swift) a carga termina em .failure e o cartão mostra o aviso.
public import Foundation
public import OpenSwiftUI
public import StoreKit

// MARK: - configuração

public struct SubscriptionOfferViewStyleConfiguration {
    @MainActor @preconcurrency
    public struct Icon: View {
        internal let _icone: AnyView

        @MainActor @preconcurrency
        public var body: some View { _icone }
    }

    public let activeOffer: Product.SubscriptionOffer?
    public let icon: SubscriptionOfferViewStyleConfiguration.Icon
    public let state: Product.CollectionTaskState
    public let subscriptionStatus: [Product.SubscriptionInfo.Status]
    public var visibleSubscription: Product?
    internal let _assina: @MainActor (Product, Product.SubscriptionOffer?) -> Void
    internal let _detalhes: (@MainActor () -> Void)?

    public var subscriptionGroupDisplayName: String {
        subscriptions?.first?.subscription?.subscriptionGroupID ?? ""
    }

    public var subscriptions: [Product]? { state.products }

    public func subscribe() {
        guard let p = visibleSubscription else { return }
        MainActor.assumeIsolated { _assina(p, activeOffer) }
    }

    public func displayDetails() {
        MainActor.assumeIsolated { _detalhes?() }
    }
}

extension SubscriptionOfferViewStyleConfiguration: @unchecked Sendable {}
extension SubscriptionOfferViewStyleConfiguration.Icon: Sendable {}

// MARK: - estilos

@MainActor
public protocol SubscriptionOfferViewStyle {
    typealias Configuration = SubscriptionOfferViewStyleConfiguration
    associatedtype Body: View
    @ViewBuilder @MainActor func makeBody(configuration: Self.Configuration) -> Self.Body
}

internal struct _MOSEstiloDeOfertaApagado: @unchecked Sendable {
    let corpo: @MainActor (SubscriptionOfferViewStyleConfiguration) -> AnyView
    nonisolated init<S: SubscriptionOfferViewStyle>(_ s: S) {
        corpo = { AnyView(s.makeBody(configuration: $0)) }
    }
}

internal struct _MOSAjustesDaOferta: @unchecked Sendable {
    var estilo = _MOSEstiloDeOfertaApagado(AutomaticSubscriptionOfferViewStyle())
    var detalhes: (() -> ())?
    var botaoDeDetalhes: Visibility = .automatic
}

internal struct _MOSChaveDosAjustesDaOferta: EnvironmentKey {
    static let defaultValue = _MOSAjustesDaOferta()
}

extension EnvironmentValues {
    internal var _mosOferta: _MOSAjustesDaOferta {
        get { self[_MOSChaveDosAjustesDaOferta.self] }
        set { self[_MOSChaveDosAjustesDaOferta.self] = newValue }
    }
}

/// o cartão da oferta: ícone, nome e preço da assinatura visível, o botão de assinar e o de detalhes
internal struct _MOSCartaoDeOferta: View {
    let configuracao: SubscriptionOfferViewStyleConfiguration
    let compacto: Bool
    @Environment(\._mosOferta) var ajustes

    var mostraDetalhes: Bool {
        switch ajustes.botaoDeDetalhes {
        case .hidden: return false
        case .visible: return true
        default: return configuracao._detalhes != nil
        }
    }

    var body: some View {
        HStack(spacing: 10) {
            configuracao.icon
                .frame(width: compacto ? 32 : 48, height: compacto ? 32 : 48)
                .clipShape(RoundedRectangle(cornerRadius: 10))
            VStack(alignment: .leading, spacing: 2) {
                switch configuracao.state {
                case .loading:
                    ProgressView()
                case .failure(let e):
                    Text(e.localizedDescription).foregroundStyle(.secondary)
                case .success:
                    if let p = configuracao.visibleSubscription {
                        Text(p.displayName).font(.headline)
                        Text(_mosResumo(p, oferta: configuracao.activeOffer))
                            .font(.subheadline).foregroundStyle(.secondary)
                        if mostraDetalhes {
                            Button("Detalhes") { configuracao.displayDetails() }
                                .buttonStyle(.plain)
                                .foregroundStyle(Color.accentColor)
                        }
                    } else {
                        Text("Assinatura indisponível").foregroundStyle(.secondary)
                    }
                }
            }
            Spacer(minLength: 8)
            if configuracao.visibleSubscription != nil {
                Button(configuracao.activeOffer?.paymentMode == .freeTrial ? "Experimentar" : "Assinar") {
                    configuracao.subscribe()
                }
                .buttonStyle(.borderedProminent)
            }
        }
        .padding(compacto ? 8 : 12)
    }
}

@MainActor
public struct AutomaticSubscriptionOfferViewStyle: Sendable, SubscriptionOfferViewStyle {
    nonisolated public init() {}

    @MainActor
    public func makeBody(configuration: AutomaticSubscriptionOfferViewStyle.Configuration) -> some View {
        _MOSCartaoDeOferta(configuracao: configuration, compacto: false)
    }
}

extension SubscriptionOfferViewStyle where Self == AutomaticSubscriptionOfferViewStyle {
    nonisolated public static var automatic: AutomaticSubscriptionOfferViewStyle { AutomaticSubscriptionOfferViewStyle() }
}

@MainActor
public struct CompactSubscriptionOfferViewStyle: Sendable, SubscriptionOfferViewStyle {
    nonisolated public init() {}

    @MainActor
    public func makeBody(configuration: CompactSubscriptionOfferViewStyle.Configuration) -> some View {
        _MOSCartaoDeOferta(configuracao: configuration, compacto: true)
    }
}

extension SubscriptionOfferViewStyle where Self == CompactSubscriptionOfferViewStyle {
    nonisolated public static var compact: CompactSubscriptionOfferViewStyle { CompactSubscriptionOfferViewStyle() }
}

public struct SubscriptionOfferViewButtonKind {
    internal let _n: Int
    public static var detailLink: SubscriptionOfferViewButtonKind { .init(_n: 0) }
}

extension SubscriptionOfferViewButtonKind: Sendable {}

extension View {
    nonisolated public func subscriptionOfferViewStyle(_ style: some SubscriptionOfferViewStyle) -> some View {
        let s = _MOSEstiloDeOfertaApagado(style)
        return transformEnvironment(\._mosOferta) { $0.estilo = s }
    }

    nonisolated public func subscriptionOfferViewButtonVisibility(_ visibility: Visibility,
                                                                  for buttonKinds: SubscriptionOfferViewButtonKind...) -> some View {
        let detalhe = buttonKinds.contains { $0._n == 0 }
        return transformEnvironment(\._mosOferta) { if detalhe { $0.botaoDeDetalhes = visibility } }
    }

    nonisolated public func subscriptionOfferViewDetailAction(_ action: (() -> ())?) -> some View {
        transformEnvironment(\._mosOferta) { $0.detalhes = action }
    }
}

// MARK: - SubscriptionOfferView

internal enum _MOSFonteDaOferta {
    case id(Product.ID)
    case produto(Product)
    case grupo(String, Product.SubscriptionRelationship)
}

@MainActor
internal struct _MOSCorpoDaOferta: View {
    let fonte: _MOSFonteDaOferta
    let icone: (ProductIconPhase) -> AnyView
    let substituto: AnyView
    @State var estado: Product.CollectionTaskState = .loading
    @State var status: [Product.SubscriptionInfo.Status] = []
    @Environment(\._mosOferta) var ajustes
    @Environment(\._mosLoja) var loja
    @Environment(\.purchase) var compra

    var chave: String {
        switch fonte {
        case .id(let i): return "id:" + i
        case .produto(let p): return "p:" + p.id
        case .grupo(let g, let r): return "g:\(g):\(r.rawValue)"
        }
    }

    /// a oferta ativa: a preferida pelo app, senão a introdutória
    func oferta(_ p: Product?) -> Product.SubscriptionOffer? {
        guard let p, let info = p.subscription else { return nil }
        var elegiveis = info.promotionalOffers
        if let i = info.introductoryOffer { elegiveis.insert(i, at: 0) }
        if let preferida = loja.ofertaPreferida { return preferida(p, info, elegiveis) }
        return info.introductoryOffer
    }

    var body: some View {
        let visivel = estado.products?.first
        let compra = self.compra
        let detalhes = ajustes.detalhes
        let cfg = SubscriptionOfferViewStyleConfiguration(
            activeOffer: oferta(visivel), icon: .init(_icone: visivel == nil ? substituto : icone(.unavailable)),
            state: estado, subscriptionStatus: status, visibleSubscription: visivel,
            _assina: { p, _ in Task { @MainActor in _ = try? await compra(p) } },
            _detalhes: detalhes.map { d in { d() } })
        return ajustes.estilo.corpo(cfg)
            .task(id: chave) {
                switch fonte {
                case .id(let i): estado = await _MOSCarga.produtos([i])
                case .produto(let p): estado = .success([p], unavailable: [])
                // a relação com a assinatura atual só a App Store resolve; sem ela, o erro de rede da loja
                case .grupo: estado = .failure(_mosSemLoja)
                }
                if let g = estado.products?.first?.subscription?.subscriptionGroupID,
                   let s = try? await Product.SubscriptionInfo.status(for: g) {
                    status = s
                }
            }
    }
}

@MainActor @preconcurrency
public struct SubscriptionOfferView<Icon, PlaceholderIcon>: View where Icon: View, PlaceholderIcon: View {
    internal let _fonte: _MOSFonteDaOferta?
    internal let _configuracao: SubscriptionOfferViewStyleConfiguration?
    internal let _icone: (ProductIconPhase) -> AnyView
    internal let _substituto: AnyView

    nonisolated internal init(fonte: _MOSFonteDaOferta, icone: @escaping (ProductIconPhase) -> AnyView, substituto: AnyView) {
        _fonte = fonte
        _configuracao = nil
        _icone = icone
        _substituto = substituto
    }

    nonisolated public init(id subscriptionID: Product.ID, @ViewBuilder icon: @escaping (ProductIconPhase) -> Icon,
                            @ViewBuilder placeholderIcon: () -> PlaceholderIcon) {
        self.init(fonte: .id(subscriptionID), icone: { AnyView(icon($0)) }, substituto: AnyView(placeholderIcon()))
    }

    nonisolated public init(id subscriptionID: Product.ID, prefersPromotionalIcon: Bool = false,
                            @ViewBuilder icon: () -> Icon, @ViewBuilder placeholderIcon: () -> PlaceholderIcon) {
        let i = AnyView(icon())
        self.init(fonte: .id(subscriptionID), icone: { _ in i }, substituto: AnyView(placeholderIcon()))
    }

    nonisolated public init(id subscriptionID: Product.ID, prefersPromotionalIcon: Bool = false,
                            @ViewBuilder icon: () -> Icon) where PlaceholderIcon == AutomaticProductPlaceholderIcon {
        let i = AnyView(icon())
        self.init(fonte: .id(subscriptionID), icone: { _ in i }, substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(id subscriptionID: Product.ID, prefersPromotionalIcon: Bool = false)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(fonte: .id(subscriptionID), icone: { _ in AnyView(AutomaticProductPlaceholderIcon()) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(_ subscription: Product, @ViewBuilder icon: @escaping (ProductIconPhase) -> Icon)
        where PlaceholderIcon == EmptyView {
        self.init(fonte: .produto(subscription), icone: { AnyView(icon($0)) }, substituto: AnyView(icon(.loading)))
    }

    nonisolated public init(_ subscription: Product, prefersPromotionalIcon: Bool = false, @ViewBuilder icon: () -> Icon)
        where PlaceholderIcon == EmptyView {
        let i = AnyView(icon())
        self.init(fonte: .produto(subscription), icone: { _ in i }, substituto: i)
    }

    nonisolated public init(_ subscription: Product, prefersPromotionalIcon: Bool = true)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(fonte: .produto(subscription), icone: { _ in AnyView(AutomaticProductPlaceholderIcon()) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(_ configuration: SubscriptionOfferViewStyleConfiguration)
        where Icon == SubscriptionOfferViewStyleConfiguration.Icon, PlaceholderIcon == SubscriptionOfferViewStyleConfiguration.Icon {
        _fonte = nil
        _configuracao = configuration
        _icone = { _ in AnyView(configuration.icon) }
        _substituto = AnyView(configuration.icon)
    }

    nonisolated public init(groupID: String, visibleRelationship: Product.SubscriptionRelationship,
                            @ViewBuilder icon: () -> Icon, @ViewBuilder placeholderIcon: () -> PlaceholderIcon) {
        let i = AnyView(icon())
        self.init(fonte: .grupo(groupID, visibleRelationship), icone: { _ in i }, substituto: AnyView(placeholderIcon()))
    }

    nonisolated public init(groupID: String, visibleRelationship: Product.SubscriptionRelationship,
                            @ViewBuilder icon: () -> Icon) where PlaceholderIcon == AutomaticProductPlaceholderIcon {
        let i = AnyView(icon())
        self.init(fonte: .grupo(groupID, visibleRelationship), icone: { _ in i },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    nonisolated public init(groupID: String, visibleRelationship: Product.SubscriptionRelationship)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(groupID: groupID, visibleRelationship: visibleRelationship, useAppIcon: false)
    }

    /// com useAppIcon o ícone é o do app (o Bundle não tem a imagem no mOS: fica o substituto)
    nonisolated public init(groupID: String, visibleRelationship: Product.SubscriptionRelationship, useAppIcon: Bool)
        where Icon == EmptyView, PlaceholderIcon == EmptyView {
        self.init(fonte: .grupo(groupID, visibleRelationship), icone: { _ in AnyView(AutomaticProductPlaceholderIcon()) },
                  substituto: AnyView(AutomaticProductPlaceholderIcon()))
    }

    @MainActor @preconcurrency
    public var body: some View {
        if let c = _configuracao {
            _MOSCartaoDeOferta(configuracao: c, compacto: false)
        } else if let f = _fonte {
            _MOSCorpoDaOferta(fonte: f, icone: _icone, substituto: _substituto)
        }
    }
}

extension SubscriptionOfferView: @unchecked Sendable {}
