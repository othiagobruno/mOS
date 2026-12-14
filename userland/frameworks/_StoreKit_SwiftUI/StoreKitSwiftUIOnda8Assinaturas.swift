// mOS — _StoreKit_SwiftUI: SubscriptionStoreView, a configuração e os estilos de controle, o seletor e o botão de
// assinatura, os posicionamentos, fundos, rótulos, políticas e as ofertas preferidas.
//
// A SubscriptionStoreView carrega as assinaturas (pelos ids, pela lista dada ou pelo grupo) e monta a
// SubscriptionStoreControlStyleConfiguration com as opções, as seções do StoreContent e a oferta ativa de cada
// opção; o estilo de controle do ambiente desenha as opções e o botão de assinar, que compra pelo PurchaseAction.
// O grupo só a App Store resolve: sem loja (StoreKitSwiftUIOnda8Tarefas.swift) a carga termina com o erro de rede
// e a view mostra o conteúdo de marketing, o aviso e os botões auxiliares (restaurar compras, políticas).
public import Foundation
public import OpenSwiftUI
public import StoreKit

// MARK: - posicionamentos

public struct SubscriptionStoreControlPlacementKey: Hashable, Sendable {
    internal let _n: Int
    internal static var _automatico: SubscriptionStoreControlPlacementKey { .init(_n: 0) }
    public static var scrollView: SubscriptionStoreControlPlacementKey { .init(_n: 1) }
    public static var bottomBar: SubscriptionStoreControlPlacementKey { .init(_n: 2) }
    public static var buttonsInBottomBar: SubscriptionStoreControlPlacementKey { .init(_n: 3) }
    public static var leading: SubscriptionStoreControlPlacementKey { .init(_n: 4) }
    public static var trailing: SubscriptionStoreControlPlacementKey { .init(_n: 5) }
    public static var bottom: SubscriptionStoreControlPlacementKey { .init(_n: 6) }
}

public protocol SubscriptionStoreControlPlacement: RawRepresentable where Self.RawValue == SubscriptionStoreControlPlacementKey {
    static var automatic: Self { get }
}

public struct AutomaticSubscriptionStoreControlPlacement: SubscriptionStoreControlPlacement {
    internal let _chave: SubscriptionStoreControlPlacementKey
    public var rawValue: SubscriptionStoreControlPlacementKey { _chave }
    public init(rawValue: SubscriptionStoreControlPlacementKey) { _chave = rawValue }
    public static var automatic: AutomaticSubscriptionStoreControlPlacement { .init(rawValue: ._automatico) }
    public static var scrollView: AutomaticSubscriptionStoreControlPlacement { .init(rawValue: .scrollView) }
    public static var bottomBar: AutomaticSubscriptionStoreControlPlacement { .init(rawValue: .bottomBar) }
    public static var buttonsInBottomBar: AutomaticSubscriptionStoreControlPlacement { .init(rawValue: .buttonsInBottomBar) }
    public static var leading: AutomaticSubscriptionStoreControlPlacement { .init(rawValue: .leading) }
    public static var trailing: AutomaticSubscriptionStoreControlPlacement { .init(rawValue: .trailing) }
    public static var bottom: AutomaticSubscriptionStoreControlPlacement { .init(rawValue: .bottom) }
    public typealias RawValue = SubscriptionStoreControlPlacementKey
}

// MARK: - configuração

public struct SubscriptionStoreControlStyleConfiguration {
    @MainActor @preconcurrency
    public struct Icon: View {
        @usableFromInline
        @MainActor @preconcurrency internal var icon: AnyView

        nonisolated internal init(icon: AnyView) { self.icon = icon }

        @MainActor @preconcurrency
        public var body: some View { icon }
    }

    public struct Section: Identifiable {
        public struct ID: Hashable {
            internal let _n: Int
        }

        @MainActor @preconcurrency
        public struct Header: View {
            internal let _v: AnyView
            @MainActor @preconcurrency public var body: some View { _v }
        }

        @MainActor @preconcurrency
        public struct Footer: View {
            internal let _v: AnyView
            @MainActor @preconcurrency public var body: some View { _v }
        }

        public var id: SubscriptionStoreControlStyleConfiguration.Section.ID
        public var header: SubscriptionStoreControlStyleConfiguration.Section.Header?
        public var options: [SubscriptionStoreControlStyleConfiguration.Option]
        public var footer: SubscriptionStoreControlStyleConfiguration.Section.Footer?
    }

    @dynamicMemberLookup
    public struct Option {
        internal let _assinatura: Product
        internal let _oferta: Product.SubscriptionOffer?
        internal let _icone: Icon?
        internal let _assina: @MainActor (Product, Product.SubscriptionOffer?) -> Void

        public var subscription: Product { _read { yield _assinatura } }
        public var activeOffer: Product.SubscriptionOffer? { _read { yield _oferta } }
        public var icon: SubscriptionStoreControlStyleConfiguration.Icon? { _icone }

        public func subscribe() {
            MainActor.assumeIsolated { _assina(_assinatura, _oferta) }
        }

        public subscript<T>(dynamicMember keyPath: KeyPath<Product, T>) -> T { _assinatura[keyPath: keyPath] }
        public subscript<T>(dynamicMember keyPath: KeyPath<Product.SubscriptionInfo, T>) -> T? {
            _assinatura.subscription.map { $0[keyPath: keyPath] }
        }
        public subscript<T>(dynamicMember keyPath: KeyPath<Product.SubscriptionInfo, T?>) -> T? {
            _assinatura.subscription.flatMap { $0[keyPath: keyPath] }
        }
    }

    @dynamicMemberLookup
    public struct PickerOption {
        internal let _opcao: Option
        public let isSelected: Bool

        public var subscription: Product { _read { yield _opcao._assinatura } }
        public var icon: SubscriptionStoreControlStyleConfiguration.Icon? { _opcao._icone }
        public var activeOffer: Product.SubscriptionOffer? { _read { yield _opcao._oferta } }

        public subscript<T>(dynamicMember keyPath: KeyPath<Product, T>) -> T { _opcao[dynamicMember: keyPath] }
        public subscript<T>(dynamicMember keyPath: KeyPath<Product.SubscriptionInfo, T>) -> T? {
            _opcao[dynamicMember: keyPath]
        }
        public subscript<T>(dynamicMember keyPath: KeyPath<Product.SubscriptionInfo, T?>) -> T? {
            _opcao[dynamicMember: keyPath]
        }
    }

    internal let _descricao: Visibility
    internal let _nomeDoGrupo: String
    internal let _renovacao: Product?
    internal let _secoes: [Section]
    internal let _todas: [Product]
    internal let _elegivelIntro: Bool
    internal let _planoAtual: Product.ID?
    internal let _planoOculto: Product?
    internal let _marketing: AnyView
    internal let _acao: @MainActor (Product.ID) -> Void

    public var descriptionVisibility: Visibility { _descricao }
    public var groupDisplayName: String { _nomeDoGrupo }
    public var autoRenewPreference: Product? { _renovacao }
    public var sections: [SubscriptionStoreControlStyleConfiguration.Section] { _secoes }
    public var options: [SubscriptionStoreControlStyleConfiguration.Option] { _secoes.flatMap(\.options) }
    public var allOptions: [Product] { _todas }
}

extension SubscriptionStoreControlStyleConfiguration.Option: Identifiable {
    public var id: Product.ID { _assinatura.id }
    public typealias ID = Product.ID
}

extension SubscriptionStoreControlStyleConfiguration.Option: Equatable {
    public static func == (lhs: SubscriptionStoreControlStyleConfiguration.Option,
                           rhs: SubscriptionStoreControlStyleConfiguration.Option) -> Bool {
        lhs._assinatura == rhs._assinatura && lhs._oferta == rhs._oferta
    }
}

extension SubscriptionStoreControlStyleConfiguration.Option: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_assinatura)
        hasher.combine(_oferta)
    }
}

extension SubscriptionStoreControlStyleConfiguration.PickerOption: Identifiable {
    public var id: Product.ID { _opcao.id }
    public typealias ID = Product.ID
}

extension SubscriptionStoreControlStyleConfiguration.PickerOption: Equatable {
    public static func == (a: SubscriptionStoreControlStyleConfiguration.PickerOption,
                           b: SubscriptionStoreControlStyleConfiguration.PickerOption) -> Bool {
        a._opcao == b._opcao && a.isSelected == b.isSelected
    }
}

extension SubscriptionStoreControlStyleConfiguration.PickerOption: Hashable {
    public func hash(into hasher: inout Hasher) {
        hasher.combine(_opcao)
        hasher.combine(isSelected)
    }
}

extension SubscriptionStoreControlStyleConfiguration {
    @usableFromInline
    internal var visibleSubscriptionPlansInternal: [Product] { options.map(\.subscription) }

    @usableFromInline
    internal var isEligibleForIntroOfferInternal: Bool { _elegivelIntro }

    @usableFromInline
    internal var currentPlanIDInternal: Product.ID? { _planoAtual }

    @usableFromInline
    internal var hiddenCurrentPlanInternal: Product? { _planoOculto }

    @usableFromInline
    internal func actionInternal(productID: Product.ID) {
        MainActor.assumeIsolated { _acao(productID) }
    }

    @usableFromInline
    @MainActor @preconcurrency
    internal struct MarketingContent: View {
        @usableFromInline
        @MainActor @preconcurrency internal var content: AnyView

        @usableFromInline
        @MainActor @preconcurrency internal var body: some View { content }
    }

    @usableFromInline
    internal var marketingContentInternal: SubscriptionStoreControlStyleConfiguration.MarketingContent {
        MarketingContent(content: _marketing)
    }
}

extension SubscriptionStoreControlStyleConfiguration.Icon: Sendable {}
extension SubscriptionStoreControlStyleConfiguration.Section.Header: Sendable {}
extension SubscriptionStoreControlStyleConfiguration.Section.Footer: Sendable {}
extension SubscriptionStoreControlStyleConfiguration.MarketingContent: Sendable {}

// MARK: - estilo de controle

@preconcurrency @MainActor
public protocol SubscriptionStoreControlStyle {
    associatedtype Body: View
    associatedtype Placement: SubscriptionStoreControlPlacement = AutomaticSubscriptionStoreControlPlacement
    typealias Configuration = SubscriptionStoreControlStyleConfiguration
    @ViewBuilder @MainActor @preconcurrency func makeBody(configuration: Self.Configuration) -> Self.Body
}

extension SubscriptionStoreControlStyle {
    public typealias SubscriptionPickerOption = SubscriptionStorePickerOption
    public typealias SubscribeButton = SubscriptionStoreButton
    public typealias SubscriptionPicker = SubscriptionStorePicker
}

/// o estilo de controle sem o tipo, com o posicionamento pedido
internal struct _MOSEstiloDeControleApagado: @unchecked Sendable {
    let corpo: @MainActor (SubscriptionStoreControlStyleConfiguration) -> AnyView
    let posicao: SubscriptionStoreControlPlacementKey
    nonisolated init<S: SubscriptionStoreControlStyle>(_ s: S, posicao: SubscriptionStoreControlPlacementKey) {
        corpo = { AnyView(s.makeBody(configuration: $0)) }
        self.posicao = posicao
    }
}

/// o que os modificadores das assinaturas guardam no ambiente
internal struct _MOSAjustesDaLoja: @unchecked Sendable {
    var estilo = _MOSEstiloDeControleApagado(AutomaticSubscriptionStoreControlStyle(), posicao: ._automatico)
    var fundoDoControle: AnyShapeStyle?
    var fundoAutomatico = 0
    var fundoDoItem: AnyShapeStyle?
    var formaDoItem: AnyShape?
    var rotulo = SubscriptionStoreButtonLabel.automatic
    var entrar: (() -> ())?
    var icone: ((Product, Product.SubscriptionInfo) -> AnyView)?
    var politicaURL: [SubscriptionStorePolicyKind: URL] = [:]
    var politicaDestino: [SubscriptionStorePolicyKind: AnyView] = [:]
    var politicaCor: (AnyShapeStyle, AnyShapeStyle)?
    var estiloDosGrupos = SubscriptionOptionGroupStyleOutput()
    var ofertaPreferida: ((Product, Product.SubscriptionInfo, [Product.SubscriptionOffer]) -> Product.SubscriptionOffer?)?
    var ofertaPromocional: ((Product, Product.SubscriptionInfo) -> Product.SubscriptionOffer?)?
    var jwsPromocional: ((Product, Product.SubscriptionInfo, Product.SubscriptionOffer) async throws -> String)?
    var aplicaIntro: ((Product, Product.SubscriptionInfo) -> Bool)?
    var jwsIntro: ((Product, Product.SubscriptionInfo) async throws -> String)?
}

internal struct _MOSChaveDosAjustesDaLoja: EnvironmentKey {
    static let defaultValue = _MOSAjustesDaLoja()
}
internal struct _MOSChaveDaConfiguracao: EnvironmentKey {
    static let defaultValue: SubscriptionStoreControlStyleConfiguration? = nil
}
internal struct _MOSChaveDaSelecao: EnvironmentKey {
    static let defaultValue: Binding<SubscriptionStoreControlStyleConfiguration.Option?>? = nil
}

extension EnvironmentValues {
    internal var _mosLoja: _MOSAjustesDaLoja {
        get { self[_MOSChaveDosAjustesDaLoja.self] }
        set { self[_MOSChaveDosAjustesDaLoja.self] = newValue }
    }
    internal var _mosConfiguracao: SubscriptionStoreControlStyleConfiguration? {
        get { self[_MOSChaveDaConfiguracao.self] }
        set { self[_MOSChaveDaConfiguracao.self] = newValue }
    }
    internal var _mosSelecao: Binding<SubscriptionStoreControlStyleConfiguration.Option?>? {
        get { self[_MOSChaveDaSelecao.self] }
        set { self[_MOSChaveDaSelecao.self] = newValue }
    }
}

extension View {
    nonisolated public func subscriptionStoreControlStyle(_ style: some SubscriptionStoreControlStyle) -> some View {
        transformEnvironment(\._mosLoja) { $0.estilo = _MOSEstiloDeControleApagado(style, posicao: ._automatico) }
    }

    nonisolated public func subscriptionStoreControlStyle<S>(_ style: S, placement: S.Placement) -> some View
        where S: SubscriptionStoreControlStyle {
        transformEnvironment(\._mosLoja) { $0.estilo = _MOSEstiloDeControleApagado(style, posicao: placement.rawValue) }
    }
}

/// a lista de opções com marcação: o desenho dos estilos de seletor
internal struct _MOSListaDeOpcoes: View {
    let configuracao: SubscriptionStoreControlStyleConfiguration
    let destaque: Bool
    let compacto: Bool
    @State var selecionada: SubscriptionStoreControlStyleConfiguration.Option?

    var body: some View {
        let sel = Binding(get: { selecionada ?? configuracao.options.first }, set: { selecionada = $0 })
        return VStack(spacing: compacto ? 4 : 8) {
            ForEach(configuracao.sections) { s in
                if let h = s.header { h.font(.headline) }
                ForEach(s.options) { o in
                    SubscriptionStorePickerOption(o)
                        .environment(\._mosSelecao, sel)
                }
                if let f = s.footer { f.font(.footnote).foregroundStyle(.secondary) }
            }
            if let o = sel.wrappedValue {
                SubscriptionStoreButton(o)
                    .controlSize(destaque ? .large : .regular)
            }
        }
    }
}

@MainActor @preconcurrency
public struct AutomaticSubscriptionStoreControlStyle: SubscriptionStoreControlStyle {
    public struct Placement: SubscriptionStoreControlPlacement {
        internal let _chave: SubscriptionStoreControlPlacementKey
        public var rawValue: SubscriptionStoreControlPlacementKey { _chave }
        public init?(rawValue: SubscriptionStoreControlPlacementKey) {
            guard rawValue == ._automatico else { return nil }
            _chave = rawValue
        }
        public static var automatic: AutomaticSubscriptionStoreControlStyle.Placement { .init(rawValue: ._automatico)! }
        public typealias RawValue = SubscriptionStoreControlPlacementKey
    }

    @MainActor @preconcurrency public init() {}

    @MainActor @preconcurrency
    public func makeBody(configuration: AutomaticSubscriptionStoreControlStyle.Configuration) -> some View {
        _MOSListaDeOpcoes(configuracao: configuration, destaque: false, compacto: false)
    }
}

extension SubscriptionStoreControlStyle where Self == AutomaticSubscriptionStoreControlStyle {
    @MainActor @preconcurrency
    public static var automatic: AutomaticSubscriptionStoreControlStyle { AutomaticSubscriptionStoreControlStyle() }
}

@MainActor @preconcurrency
public struct PickerSubscriptionStoreControlStyle: SubscriptionStoreControlStyle {
    public struct Placement: SubscriptionStoreControlPlacement {
        internal let _chave: SubscriptionStoreControlPlacementKey
        public var rawValue: SubscriptionStoreControlPlacementKey { _chave }
        public init?(rawValue: SubscriptionStoreControlPlacementKey) {
            guard [._automatico, .scrollView, .buttonsInBottomBar].contains(rawValue) else { return nil }
            _chave = rawValue
        }
        public static var automatic: PickerSubscriptionStoreControlStyle.Placement { .init(rawValue: ._automatico)! }
        public static var scrollView: PickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .scrollView)! }
        public static var buttonsInBottomBar: PickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .buttonsInBottomBar)! }
        public typealias RawValue = SubscriptionStoreControlPlacementKey
    }

    @MainActor @preconcurrency public init() {}

    @MainActor @preconcurrency
    public func makeBody(configuration: PickerSubscriptionStoreControlStyle.Configuration) -> some View {
        _MOSListaDeOpcoes(configuracao: configuration, destaque: false, compacto: false)
    }
}

extension SubscriptionStoreControlStyle where Self == PickerSubscriptionStoreControlStyle {
    @MainActor @preconcurrency
    public static var picker: PickerSubscriptionStoreControlStyle { PickerSubscriptionStoreControlStyle() }
}

@MainActor @preconcurrency
public struct ProminentPickerSubscriptionStoreControlStyle: SubscriptionStoreControlStyle {
    public typealias Placement = PickerSubscriptionStoreControlStyle.Placement

    @MainActor @preconcurrency public init() {}

    @MainActor @preconcurrency
    public func makeBody(configuration: ProminentPickerSubscriptionStoreControlStyle.Configuration) -> some View {
        _MOSListaDeOpcoes(configuracao: configuration, destaque: true, compacto: false)
    }
}

extension SubscriptionStoreControlStyle where Self == ProminentPickerSubscriptionStoreControlStyle {
    @MainActor @preconcurrency
    public static var prominentPicker: ProminentPickerSubscriptionStoreControlStyle { ProminentPickerSubscriptionStoreControlStyle() }
}

/// os quatro posicionamentos dos seletores compacto e paginado
internal let _mosPosicoesDeSeletor: [SubscriptionStoreControlPlacementKey] =
    [._automatico, .scrollView, .bottomBar, .buttonsInBottomBar]

@MainActor @preconcurrency
public struct CompactPickerSubscriptionStoreControlStyle: SubscriptionStoreControlStyle {
    public struct Placement: SubscriptionStoreControlPlacement {
        internal let _chave: SubscriptionStoreControlPlacementKey
        public var rawValue: SubscriptionStoreControlPlacementKey { _chave }
        public init?(rawValue: SubscriptionStoreControlPlacementKey) {
            guard _mosPosicoesDeSeletor.contains(rawValue) else { return nil }
            _chave = rawValue
        }
        public static var automatic: CompactPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: ._automatico)! }
        public static var scrollView: CompactPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .scrollView)! }
        public static var bottomBar: CompactPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .bottomBar)! }
        public static var buttonsInBottomBar: CompactPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .buttonsInBottomBar)! }
        public typealias RawValue = SubscriptionStoreControlPlacementKey
    }

    @MainActor @preconcurrency public init() {}

    @MainActor @preconcurrency
    public func makeBody(configuration: CompactPickerSubscriptionStoreControlStyle.Configuration) -> some View {
        _MOSListaDeOpcoes(configuracao: configuration, destaque: false, compacto: true)
    }
}

extension SubscriptionStoreControlStyle where Self == CompactPickerSubscriptionStoreControlStyle {
    @MainActor @preconcurrency
    public static var compactPicker: CompactPickerSubscriptionStoreControlStyle { CompactPickerSubscriptionStoreControlStyle() }
}

/// as opções uma por página: a seta anda pelas opções e o botão assina a da página
internal struct _MOSOpcoesPaginadas: View {
    let configuracao: SubscriptionStoreControlStyleConfiguration
    let destaque: Bool
    @State var pagina = 0

    var body: some View {
        let opcoes = configuracao.options
        return VStack(spacing: 8) {
            if opcoes.indices.contains(pagina) {
                let o = opcoes[pagina]
                HStack {
                    Button { pagina = max(0, pagina - 1) } label: { Image(systemName: "chevron.left") }
                        .disabled(pagina == 0)
                    SubscriptionStorePickerOption(o)
                        .environment(\._mosSelecao, .constant(o))
                    Button { pagina = min(opcoes.count - 1, pagina + 1) } label: { Image(systemName: "chevron.right") }
                        .disabled(pagina >= opcoes.count - 1)
                }
                SubscriptionStoreButton(o).controlSize(destaque ? .large : .regular)
            }
        }
    }
}

@MainActor @preconcurrency
public struct PagedPickerSubscriptionStoreControlStyle: SubscriptionStoreControlStyle {
    public struct Placement: SubscriptionStoreControlPlacement {
        internal let _chave: SubscriptionStoreControlPlacementKey
        public var rawValue: SubscriptionStoreControlPlacementKey { _chave }
        public init?(rawValue: SubscriptionStoreControlPlacementKey) {
            guard _mosPosicoesDeSeletor.contains(rawValue) else { return nil }
            _chave = rawValue
        }
        public static var automatic: PagedPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: ._automatico)! }
        public static var scrollView: PagedPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .scrollView)! }
        public static var bottomBar: PagedPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .bottomBar)! }
        public static var buttonsInBottomBar: PagedPickerSubscriptionStoreControlStyle.Placement { .init(rawValue: .buttonsInBottomBar)! }
        public typealias RawValue = SubscriptionStoreControlPlacementKey
    }

    @MainActor @preconcurrency public init() {}

    @MainActor @preconcurrency
    public func makeBody(configuration: PagedPickerSubscriptionStoreControlStyle.Configuration) -> some View {
        _MOSOpcoesPaginadas(configuracao: configuration, destaque: false)
    }
}

extension SubscriptionStoreControlStyle where Self == PagedPickerSubscriptionStoreControlStyle {
    @MainActor @preconcurrency
    public static var pagedPicker: PagedPickerSubscriptionStoreControlStyle { PagedPickerSubscriptionStoreControlStyle() }
}

@MainActor @preconcurrency
public struct PagedProminentPickerSubscriptionStoreControlStyle: SubscriptionStoreControlStyle {
    public typealias Placement = PagedPickerSubscriptionStoreControlStyle.Placement

    @MainActor @preconcurrency public init() {}

    @MainActor @preconcurrency
    public func makeBody(configuration: PagedProminentPickerSubscriptionStoreControlStyle.Configuration) -> some View {
        _MOSOpcoesPaginadas(configuracao: configuration, destaque: true)
    }
}

extension SubscriptionStoreControlStyle where Self == PagedProminentPickerSubscriptionStoreControlStyle {
    @MainActor @preconcurrency
    public static var pagedProminentPicker: PagedProminentPickerSubscriptionStoreControlStyle {
        PagedProminentPickerSubscriptionStoreControlStyle()
    }
}

@MainActor @preconcurrency
public struct ButtonsSubscriptionStoreControlStyle: SubscriptionStoreControlStyle {
    public struct Placement: SubscriptionStoreControlPlacement {
        internal let _chave: SubscriptionStoreControlPlacementKey
        public var rawValue: SubscriptionStoreControlPlacementKey { _chave }
        public init?(rawValue: SubscriptionStoreControlPlacementKey) {
            guard [._automatico, .bottom, .leading, .trailing, .scrollView, .bottomBar].contains(rawValue) else { return nil }
            _chave = rawValue
        }
        public static var automatic: ButtonsSubscriptionStoreControlStyle.Placement { .init(rawValue: ._automatico)! }
        public static var bottom: ButtonsSubscriptionStoreControlStyle.Placement { .init(rawValue: .bottom)! }
        public static var leading: ButtonsSubscriptionStoreControlStyle.Placement { .init(rawValue: .leading)! }
        public static var trailing: ButtonsSubscriptionStoreControlStyle.Placement { .init(rawValue: .trailing)! }
        public static var scrollView: ButtonsSubscriptionStoreControlStyle.Placement { .init(rawValue: .scrollView)! }
        public static var bottomBar: ButtonsSubscriptionStoreControlStyle.Placement { .init(rawValue: .bottomBar)! }
        public typealias RawValue = SubscriptionStoreControlPlacementKey
    }

    @MainActor @preconcurrency public init() {}

    /// um botão de assinar por opção
    @MainActor @preconcurrency
    public func makeBody(configuration: ButtonsSubscriptionStoreControlStyle.Configuration) -> some View {
        VStack(spacing: 8) {
            ForEach(configuration.options) { o in SubscriptionStoreButton(o) }
        }
    }
}

extension SubscriptionStoreControlStyle where Self == ButtonsSubscriptionStoreControlStyle {
    @MainActor @preconcurrency
    public static var buttons: ButtonsSubscriptionStoreControlStyle { ButtonsSubscriptionStoreControlStyle() }
}

extension AutomaticSubscriptionStoreControlStyle: Sendable {}
extension PickerSubscriptionStoreControlStyle: Sendable {}
extension ProminentPickerSubscriptionStoreControlStyle: Sendable {}
extension CompactPickerSubscriptionStoreControlStyle: Sendable {}
extension PagedPickerSubscriptionStoreControlStyle: Sendable {}
extension PagedProminentPickerSubscriptionStoreControlStyle: Sendable {}
extension ButtonsSubscriptionStoreControlStyle: Sendable {}

// MARK: - opção, botão e seletor

/// o texto de uma opção: nome, preço por período e a oferta ativa
internal func _mosResumo(_ p: Product, oferta: Product.SubscriptionOffer?) -> String {
    var s = p.displayPrice
    if let per = p.subscription?.subscriptionPeriod {
        let unidade: String
        switch per.unit {
        case .day: unidade = per.value == 1 ? "dia" : "dias"
        case .week: unidade = per.value == 1 ? "semana" : "semanas"
        case .month: unidade = per.value == 1 ? "mês" : "meses"
        default: unidade = per.value == 1 ? "ano" : "anos"
        }
        s += per.value == 1 ? "/\(unidade)" : " a cada \(per.value) \(unidade)"
    }
    if let o = oferta { s += " — oferta: \(o.displayPrice)" }
    return s
}

@MainActor @preconcurrency
public struct AutomaticSubscriptionStorePickerOptionLabel: View {
    internal let _opcao: SubscriptionStoreControlStyleConfiguration.PickerOption

    @MainActor @preconcurrency
    public var body: some View {
        HStack(spacing: 8) {
            if let i = _opcao.icon { i.frame(width: 28, height: 28) }
            VStack(alignment: .leading, spacing: 2) {
                Text(_opcao.subscription.displayName).font(.headline)
                Text(_mosResumo(_opcao.subscription, oferta: _opcao.activeOffer))
                    .font(.subheadline).foregroundStyle(.secondary)
            }
            Spacer()
            Image(systemName: _opcao.isSelected ? "checkmark.circle.fill" : "circle")
        }
    }
}

extension AutomaticSubscriptionStorePickerOptionLabel: Sendable {}

@MainActor @preconcurrency
public struct SubscriptionStorePickerOption<Label>: View where Label: View {
    internal let _opcao: SubscriptionStoreControlStyleConfiguration.Option
    internal let _rotulo: (SubscriptionStoreControlStyleConfiguration.PickerOption) -> Label
    @Environment(\._mosSelecao) internal var _selecao
    @Environment(\._mosLoja) internal var _ajustes

    @MainActor @preconcurrency
    public var body: some View {
        let marcada = _selecao?.wrappedValue == _opcao
        let fundo = _ajustes.fundoDoItem ?? AnyShapeStyle(Color.gray.opacity(0.12))
        let forma = _ajustes.formaDoItem ?? AnyShape(RoundedRectangle(cornerRadius: 10))
        return Button { _selecao?.wrappedValue = _opcao } label: {
            _rotulo(.init(_opcao: _opcao, isSelected: marcada))
                .padding(10)
                .background(forma.fill(fundo))
        }
        .buttonStyle(.plain)
    }
}

extension SubscriptionStorePickerOption {
    @MainActor @preconcurrency
    public init(_ option: SubscriptionStoreControlStyleConfiguration.Option,
                @ViewBuilder label: @escaping (SubscriptionStoreControlStyleConfiguration.PickerOption) -> Label) {
        _opcao = option
        _rotulo = label
    }

    @MainActor @preconcurrency
    public init(_ option: SubscriptionStoreControlStyleConfiguration.Option)
        where Label == AutomaticSubscriptionStorePickerOptionLabel {
        _opcao = option
        _rotulo = { AutomaticSubscriptionStorePickerOptionLabel(_opcao: $0) }
    }

    @MainActor @preconcurrency
    public init(_ option: SubscriptionStoreControlStyleConfiguration.PickerOption)
        where Label == AutomaticSubscriptionStorePickerOptionLabel {
        _opcao = option._opcao
        _rotulo = { AutomaticSubscriptionStorePickerOptionLabel(_opcao: $0) }
    }

    @MainActor @preconcurrency
    public init(_ option: SubscriptionStoreControlStyleConfiguration.PickerOption,
                @ViewBuilder label: @escaping (SubscriptionStoreControlStyleConfiguration.PickerOption) -> Label) {
        _opcao = option._opcao
        _rotulo = label
    }
}

extension SubscriptionStorePickerOption: @unchecked Sendable {}

@MainActor @preconcurrency
public struct SubscriptionStoreButton: View {
    internal let _opcao: SubscriptionStoreControlStyleConfiguration.Option
    @Environment(\._mosLoja) internal var _ajustes

    @MainActor @preconcurrency
    public var body: some View {
        let r = _ajustes.rotulo
        let p = _opcao.subscription
        var partes: [String] = []
        if r._conteudo & SubscriptionStoreButtonLabel._acao != 0 || r._conteudo == 0 {
            partes.append(_opcao.activeOffer?.paymentMode == .freeTrial ? "Experimentar grátis" : "Assinar")
        }
        if r._conteudo & SubscriptionStoreButtonLabel._nome != 0 { partes.append(p.displayName) }
        if r._conteudo & SubscriptionStoreButtonLabel._preco != 0 || r._conteudo == 0 {
            partes.append(_mosResumo(p, oferta: _opcao.activeOffer))
        }
        let opcao = _opcao
        return Button { opcao.subscribe() } label: {
            Group {
                if r._linhas == 2 {
                    VStack(spacing: 2) { ForEach(partes, id: \.self) { Text($0) } }
                } else {
                    Text(partes.joined(separator: " · "))
                }
            }
            .frame(maxWidth: .infinity)
        }
        .buttonStyle(.borderedProminent)
    }
}

extension SubscriptionStoreButton {
    @MainActor @preconcurrency
    public init(_ option: SubscriptionStoreControlStyleConfiguration.Option) { _opcao = option }
}

extension SubscriptionStoreButton: Sendable {}

@MainActor @preconcurrency
public struct SubscriptionStorePicker<PickerContent, ConfirmationContent>: View
    where PickerContent: View, ConfirmationContent: View {
    internal let _configuracao: SubscriptionStoreControlStyleConfiguration?
    internal let _conteudo: (SubscriptionStoreControlStyleConfiguration) -> PickerContent
    internal let _confirmacao: (SubscriptionStoreControlStyleConfiguration.Option) -> ConfirmationContent
    internal let _selecaoExterna: Binding<SubscriptionStoreControlStyleConfiguration.Option?>?
    @State internal var _selecaoInterna: SubscriptionStoreControlStyleConfiguration.Option?
    @Environment(\._mosConfiguracao) internal var _doAmbiente

    @MainActor @preconcurrency
    public var body: some View {
        let cfg = _configuracao ?? _doAmbiente
        let sel = _selecaoExterna ?? Binding(get: { _selecaoInterna ?? cfg?.options.first }, set: { _selecaoInterna = $0 })
        return VStack(spacing: 8) {
            if let cfg {
                _conteudo(cfg).environment(\._mosSelecao, sel)
            }
            if let o = sel.wrappedValue { _confirmacao(o) }
        }
    }
}

extension SubscriptionStorePicker {
    @MainActor @preconcurrency
    public init(@ViewBuilder pickerContent: () -> PickerContent,
                @ViewBuilder confirmation: @escaping (SubscriptionStoreControlStyleConfiguration.Option) -> ConfirmationContent) {
        let c = pickerContent()
        _configuracao = nil
        _conteudo = { _ in c }
        _confirmacao = confirmation
        _selecaoExterna = nil
    }

    @MainActor @preconcurrency
    public init(_ configuration: SubscriptionStoreControlStyleConfiguration,
                @ViewBuilder pickerOptionContent: @escaping (SubscriptionStoreControlStyleConfiguration.PickerOption) -> PickerContent,
                @ViewBuilder confirmation: @escaping (SubscriptionStoreControlStyleConfiguration.Option) -> ConfirmationContent) {
        self.init(configuration, selection: nil, pickerOptionContent: pickerOptionContent, confirmation: confirmation)
    }

    @MainActor @preconcurrency
    public init(selection: Binding<SubscriptionStoreControlStyleConfiguration.Option?>,
                @ViewBuilder pickerContent: () -> PickerContent,
                @ViewBuilder confirmation: @escaping (SubscriptionStoreControlStyleConfiguration.Option) -> ConfirmationContent) {
        let c = pickerContent()
        _configuracao = nil
        _conteudo = { _ in c }
        _confirmacao = confirmation
        _selecaoExterna = selection
    }

    @MainActor @preconcurrency
    public init(_ configuration: SubscriptionStoreControlStyleConfiguration,
                selection: Binding<SubscriptionStoreControlStyleConfiguration.Option?>,
                @ViewBuilder pickerOptionContent: @escaping (SubscriptionStoreControlStyleConfiguration.PickerOption) -> PickerContent,
                @ViewBuilder confirmation: @escaping (SubscriptionStoreControlStyleConfiguration.Option) -> ConfirmationContent) {
        self.init(configuration, selection: Optional(selection), pickerOptionContent: pickerOptionContent,
                  confirmation: confirmation)
    }

    internal init(_ configuration: SubscriptionStoreControlStyleConfiguration,
                  selection: Binding<SubscriptionStoreControlStyleConfiguration.Option?>?,
                  pickerOptionContent: @escaping (SubscriptionStoreControlStyleConfiguration.PickerOption) -> PickerContent,
                  confirmation: @escaping (SubscriptionStoreControlStyleConfiguration.Option) -> ConfirmationContent) {
        _configuracao = configuration
        _selecaoExterna = selection
        _confirmacao = confirmation
        let atual = selection
        _conteudo = { cfg in
            // o rótulo de cada opção já com a marcação da seleção atual
            let sel = atual?.wrappedValue ?? cfg.options.first
            return pickerOptionContent(.init(_opcao: cfg.options.first!, isSelected: cfg.options.first == sel))
        }
    }
}

extension SubscriptionStorePicker: @unchecked Sendable {}

// MARK: - fundos, rótulos, entrar, ícones e políticas

public struct SubscriptionStoreControlBackground {
    internal let _n: Int
    public static var automatic: SubscriptionStoreControlBackground { .init(_n: 0) }
    public static var gradientMaterial: SubscriptionStoreControlBackground { .init(_n: 1) }
    public static var gradientMaterialOnScroll: SubscriptionStoreControlBackground { .init(_n: 2) }
}

extension View {
    nonisolated public func subscriptionStoreControlBackground(_ backgroundStyle: some ShapeStyle) -> some View {
        transformEnvironment(\._mosLoja) { $0.fundoDoControle = AnyShapeStyle(backgroundStyle) }
    }

    nonisolated public func subscriptionStoreControlBackground(_ backgroundStyle: SubscriptionStoreControlBackground) -> some View {
        transformEnvironment(\._mosLoja) {
            $0.fundoDoControle = nil
            $0.fundoAutomatico = backgroundStyle._n
        }
    }

    nonisolated public func subscriptionStorePickerItemBackground(_ backgroundStyle: some ShapeStyle) -> some View {
        transformEnvironment(\._mosLoja) { $0.fundoDoItem = AnyShapeStyle(backgroundStyle) }
    }

    nonisolated public func subscriptionStorePickerItemBackground(_ backgroundStyle: some ShapeStyle, in shape: some Shape) -> some View {
        transformEnvironment(\._mosLoja) {
            $0.fundoDoItem = AnyShapeStyle(backgroundStyle)
            $0.formaDoItem = AnyShape(shape)
        }
    }

    @usableFromInline
    @MainActor @preconcurrency
    internal func automaticSubscriptionStorePickerItemBackgroundInternal(_ style: (some ShapeStyle)?) -> some View {
        transformEnvironment(\._mosLoja) { $0.fundoDoItem = style.map { AnyShapeStyle($0) } }
    }

    @usableFromInline
    @MainActor @preconcurrency
    internal func subscriptionStorePickerOptionStrokeInternal(style: some ShapeStyle, lineWidth: CGFloat = 1.0) -> some View {
        overlay(RoundedRectangle(cornerRadius: 10).stroke(style, lineWidth: lineWidth))
    }

    nonisolated public func subscriptionStoreSignInAction(_ action: (() -> ())?) -> some View {
        transformEnvironment(\._mosLoja) { $0.entrar = action }
    }

    nonisolated public func subscriptionStoreControlIcon(@ViewBuilder icon: @escaping (Product, Product.SubscriptionInfo) -> some View) -> some View {
        transformEnvironment(\._mosLoja) { a in a.icone = { AnyView(icon($0, $1)) } }
    }

    nonisolated public func subscriptionStoreButtonLabel(_ label: SubscriptionStoreButtonLabel) -> some View {
        transformEnvironment(\._mosLoja) { $0.rotulo = label }
    }

    nonisolated public func subscriptionStorePolicyDestination(url: URL, for button: SubscriptionStorePolicyKind) -> some View {
        transformEnvironment(\._mosLoja) { $0.politicaURL[button] = url }
    }

    nonisolated public func subscriptionStorePolicyDestination(for button: SubscriptionStorePolicyKind,
                                                               @ViewBuilder destination: () -> some View) -> some View {
        let v = AnyView(destination())
        return transformEnvironment(\._mosLoja) { $0.politicaDestino[button] = v }
    }

    nonisolated public func subscriptionStorePolicyForegroundStyle(_ style: some ShapeStyle) -> some View {
        transformEnvironment(\._mosLoja) { $0.politicaCor = (AnyShapeStyle(style), AnyShapeStyle(style)) }
    }

    nonisolated public func subscriptionStorePolicyForegroundStyle(_ primary: some ShapeStyle, _ secondary: some ShapeStyle) -> some View {
        transformEnvironment(\._mosLoja) { $0.politicaCor = (AnyShapeStyle(primary), AnyShapeStyle(secondary)) }
    }

    nonisolated public func preferredSubscriptionOffer(
        _ offer: @escaping (_ product: Product, _ subscription: Product.SubscriptionInfo,
                            _ eligibleOffers: [Product.SubscriptionOffer]) -> Product.SubscriptionOffer?) -> some View {
        transformEnvironment(\._mosLoja) { $0.ofertaPreferida = offer }
    }

    nonisolated public func subscriptionPromotionalOffer(
        offer: @escaping (_ product: Product, _ subscriptionInfo: Product.SubscriptionInfo) -> Product.SubscriptionOffer?,
        compactJWS: @escaping (_ product: Product, _ subscriptionInfo: Product.SubscriptionInfo,
                               _ promotionalOffer: Product.SubscriptionOffer) async throws -> String) -> some View {
        transformEnvironment(\._mosLoja) {
            $0.ofertaPromocional = offer
            $0.jwsPromocional = compactJWS
        }
    }

    nonisolated public func subscriptionIntroductoryOffer(
        applyOffer: @escaping (_ product: Product, _ subscriptionInfo: Product.SubscriptionInfo) -> Bool,
        compactJWS: @escaping (_ product: Product, _ subscriptionInfo: Product.SubscriptionInfo) async throws -> String) -> some View {
        transformEnvironment(\._mosLoja) {
            $0.aplicaIntro = applyOffer
            $0.jwsIntro = compactJWS
        }
    }
}

public struct SubscriptionStoreButtonLabel: Hashable {
    internal static let _acao = 1
    internal static let _nome = 2
    internal static let _preco = 4
    /// 0 = automático, 1 = uma linha, 2 = várias linhas
    internal let _linhas: Int
    /// os pedaços do texto (0 = automático)
    internal let _conteudo: Int

    public static var automatic: SubscriptionStoreButtonLabel { .init(_linhas: 0, _conteudo: 0) }
    public static var singleLine: SubscriptionStoreButtonLabel { .init(_linhas: 1, _conteudo: 0) }
    public static var multiline: SubscriptionStoreButtonLabel { .init(_linhas: 2, _conteudo: 0) }
    public static var action: SubscriptionStoreButtonLabel { .init(_linhas: 0, _conteudo: _acao) }
    public static var displayName: SubscriptionStoreButtonLabel { .init(_linhas: 0, _conteudo: _nome) }
    public static var price: SubscriptionStoreButtonLabel { .init(_linhas: 0, _conteudo: _preco) }

    public var singleLine: SubscriptionStoreButtonLabel { .init(_linhas: 1, _conteudo: _conteudo) }
    public var multiline: SubscriptionStoreButtonLabel { .init(_linhas: 2, _conteudo: _conteudo) }
    public var action: SubscriptionStoreButtonLabel { .init(_linhas: _linhas, _conteudo: _conteudo | Self._acao) }
    public var displayName: SubscriptionStoreButtonLabel { .init(_linhas: _linhas, _conteudo: _conteudo | Self._nome) }
    public var price: SubscriptionStoreButtonLabel { .init(_linhas: _linhas, _conteudo: _conteudo | Self._preco) }
}

public struct SubscriptionStorePolicyKind: Hashable {
    internal let _n: Int
    public static var termsOfService: SubscriptionStorePolicyKind { .init(_n: 0) }
    public static var privacyPolicy: SubscriptionStorePolicyKind { .init(_n: 1) }
}

/// o ContainerBackgroundPlacement do SwiftUI do mOS só tem o nome guardado (e o init é interno ao módulo dele);
/// os lugares da loja de assinaturas são novos valores com o mesmo leiaute
internal struct _MOSLugarDeFundo { let nome: String }

extension ContainerBackgroundPlacement {
    public static var subscriptionStore: ContainerBackgroundPlacement {
        unsafeBitCast(_MOSLugarDeFundo(nome: "subscriptionStore"), to: ContainerBackgroundPlacement.self)
    }
    public static var subscriptionStoreHeader: ContainerBackgroundPlacement {
        unsafeBitCast(_MOSLugarDeFundo(nome: "subscriptionStoreHeader"), to: ContainerBackgroundPlacement.self)
    }
    public static var subscriptionStoreFullHeight: ContainerBackgroundPlacement {
        unsafeBitCast(_MOSLugarDeFundo(nome: "subscriptionStoreFullHeight"), to: ContainerBackgroundPlacement.self)
    }
}

// MARK: - itens internos (ABI)

@usableFromInline
internal struct SubscriptionItemBaseConfiguration<Icon> where Icon: View {
    internal let opcao: SubscriptionStoreControlStyleConfiguration.Option
    internal let icone: Icon?
}

@usableFromInline
internal enum SubscriptionItemBaseConfigurationCurrentOption: Hashable {
    case notSubscribed
    case isCurrent
    case currentIndex(Int)
    case hiddenCurrent(Product, Product.SubscriptionInfo)
}

// MARK: - SubscriptionStoreView

/// de onde vêm as assinaturas da loja
internal enum _MOSFonteDasAssinaturas {
    case grupo(String, Product.SubscriptionRelationship)
    case ids([Product.ID])
    case produtos([Product])
}

@MainActor @preconcurrency
public struct AutomaticSubscriptionStoreMarketingContent: View {
    nonisolated internal init() {}
    @Environment(\._mosConfiguracao) internal var _cfg

    @MainActor @preconcurrency
    public var body: some View {
        VStack(spacing: 6) {
            Image(systemName: "star.circle.fill").font(.system(size: 40))
            Text(_cfg?.groupDisplayName ?? (Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? ""))
                .font(.title2)
        }
        .padding(.vertical, 12)
    }
}

extension AutomaticSubscriptionStoreMarketingContent: Sendable {}

@MainActor @preconcurrency
public struct SubscriptionStoreView<Content>: View where Content: View {
    internal let _fonte: _MOSFonteDasAssinaturas
    internal let _marketing: Content
    internal let _itens: [_MOSItemDeLoja]
    internal let _ambiente: (inout EnvironmentValues) -> Void
    internal let _itensAdiados: (@MainActor () -> [_MOSItemDeLoja])?

    nonisolated internal init(fonte: _MOSFonteDasAssinaturas, marketing: Content, itens: [_MOSItemDeLoja],
                              ambiente: @escaping (inout EnvironmentValues) -> Void = { _ in },
                              itensAdiados: (@MainActor () -> [_MOSItemDeLoja])? = nil) {
        _fonte = fonte
        _marketing = marketing
        _itens = itens
        _ambiente = ambiente
        _itensAdiados = itensAdiados
    }

    nonisolated public init(groupID: String, visibleRelationships: Product.SubscriptionRelationship = .all,
                            @ViewBuilder marketingContent: () -> Content) {
        self.init(fonte: .grupo(groupID, visibleRelationships), marketing: marketingContent(), itens: [])
    }

    nonisolated public init(productIDs: some Collection<Product.ID>, @ViewBuilder marketingContent: () -> Content) {
        self.init(fonte: .ids(Array(productIDs)), marketing: marketingContent(), itens: [])
    }

    nonisolated public init(subscriptions: some Collection<Product>, @ViewBuilder marketingContent: () -> Content) {
        self.init(fonte: .produtos(Array(subscriptions)), marketing: marketingContent(), itens: [])
    }

    nonisolated public init(groupID: String, visibleRelationships: Product.SubscriptionRelationship = .all)
        where Content == AutomaticSubscriptionStoreMarketingContent {
        self.init(fonte: .grupo(groupID, visibleRelationships), marketing: AutomaticSubscriptionStoreMarketingContent(), itens: [])
    }

    nonisolated public init(productIDs: some Collection<Product.ID>) where Content == AutomaticSubscriptionStoreMarketingContent {
        self.init(fonte: .ids(Array(productIDs)), marketing: AutomaticSubscriptionStoreMarketingContent(), itens: [])
    }

    nonisolated public init(subscriptions: some Collection<Product>) where Content == AutomaticSubscriptionStoreMarketingContent {
        self.init(fonte: .produtos(Array(subscriptions)), marketing: AutomaticSubscriptionStoreMarketingContent(), itens: [])
    }

    /// os ajustes dos modificadores de StoreContent valem para a loja inteira
    @MainActor @preconcurrency
    public var body: some View {
        _MOSLojaDeAssinaturas(fonte: _fonte, marketing: _marketing, itens: _itens + (_itensAdiados?() ?? []))
            .transformEnvironment(\.self, transform: _ambiente)
    }
}

/// o miolo da SubscriptionStoreView: a carga, a configuração do estilo e os botões auxiliares
@MainActor
internal struct _MOSLojaDeAssinaturas<Content: View>: View {
    let _fonte: _MOSFonteDasAssinaturas
    let _marketing: Content
    let _itens: [_MOSItemDeLoja]
    @State internal var _estado: Product.CollectionTaskState = .loading
    @State internal var _atual: Product.ID?
    @State internal var _politica: SubscriptionStorePolicyKind?
    @State internal var _aviso: String?
    @Environment(\._mosLoja) internal var _ajustes
    @Environment(\._mosBotoesDaLoja) internal var _botoes
    @Environment(\._mosDescricao) internal var _descricao
    @Environment(\.purchase) internal var _compra
    @Environment(\.openURL) internal var _abre

    init(fonte: _MOSFonteDasAssinaturas, marketing: Content, itens: [_MOSItemDeLoja]) {
        _fonte = fonte
        _marketing = marketing
        _itens = itens
    }

    /// a oferta que a opção mostra: a preferida pelo app, a promocional ou a introdutória (se o app aceita)
    internal func _ofertaAtiva(_ p: Product) -> Product.SubscriptionOffer? {
        guard let info = p.subscription else { return nil }
        var elegiveis = info.promotionalOffers
        if let i = info.introductoryOffer { elegiveis.insert(i, at: 0) }
        if let preferida = _ajustes.ofertaPreferida { return preferida(p, info, elegiveis) }
        if let promo = _ajustes.ofertaPromocional?(p, info) { return promo }
        if let aplica = _ajustes.aplicaIntro, aplica(p, info) { return info.introductoryOffer }
        return nil
    }

    internal func _configuracao(_ lista: [Product]) -> SubscriptionStoreControlStyleConfiguration {
        let compra = _compra
        let assina: @MainActor (Product, Product.SubscriptionOffer?) -> Void = { p, _ in
            Task { @MainActor in _ = try? await compra(p) }
        }
        let icone = _ajustes.icone
        func opcao(_ p: Product) -> SubscriptionStoreControlStyleConfiguration.Option {
            let i = p.subscription.flatMap { info in icone.map { SubscriptionStoreControlStyleConfiguration.Icon(icon: $0(p, info)) } }
            return .init(_assinatura: p, _oferta: _ofertaAtiva(p), _icone: i, _assina: assina)
        }
        let secoes = _secoes(lista, opcao: opcao)
        let atual = _atual
        return SubscriptionStoreControlStyleConfiguration(
            _descricao: _descricao, _nomeDoGrupo: lista.first?.subscription?.subscriptionGroupID ?? "",
            _renovacao: lista.first { $0.id == atual }, _secoes: secoes, _todas: lista, _elegivelIntro: false,
            _planoAtual: atual, _planoOculto: nil, _marketing: AnyView(_marketing),
            _acao: { id in
                guard let p = lista.first(where: { $0.id == id }) else { return }
                assina(p, nil)
            })
    }

    internal func _botaoVisivel(_ k: StoreButtonKind, padrao: Bool) -> Bool {
        switch _botoes[k._n] ?? .automatic {
        case .visible: return true
        case .hidden: return false
        default: return padrao
        }
    }

    var body: some View {
        VStack(spacing: 12) {
            switch _estado {
            case .loading:
                _marketing
                ProgressView()
            case .failure(let e):
                _marketing
                Text(e.localizedDescription).foregroundStyle(.secondary)
            case .success(let lista, _):
                let cfg = _configuracao(lista)
                _marketing.environment(\._mosConfiguracao, cfg)
                _ajustes.estilo.corpo(cfg)
                    .environment(\._mosConfiguracao, cfg)
                    .padding(12)
                    .background(_ajustes.fundoDoControle ?? AnyShapeStyle(Color.clear))
            }
            HStack(spacing: 12) {
                if _botaoVisivel(.restorePurchases, padrao: true) {
                    Button("Restaurar compras") {
                        Task { @MainActor in
                            do { try await AppStore.sync() } catch { _aviso = error.localizedDescription }
                        }
                    }
                }
                if _botaoVisivel(.signIn, padrao: _ajustes.entrar != nil), let entrar = _ajustes.entrar {
                    Button("Entrar", action: entrar)
                }
                if _botaoVisivel(.policies, padrao: true) {
                    _botaoDePolitica(.termsOfService, "Termos de Serviço")
                    _botaoDePolitica(.privacyPolicy, "Política de Privacidade")
                }
            }
            .font(.footnote)
            if let a = _aviso { Text(a).font(.caption).foregroundStyle(.secondary) }
        }
        .padding(16)
        .sheet(item: Binding(get: { _politica.map(_MOSPoliticaAberta.init) }, set: { _politica = $0?.tipo })) { p in
            _ajustes.politicaDestino[p.tipo] ?? AnyView(EmptyView())
        }
        .task {
            switch _fonte {
            case .produtos(let l): _estado = .success(l.filter { $0.subscription != nil }, unavailable: [])
            case .ids(let ids): _estado = await _MOSCarga.produtos(ids)
            // o grupo só a App Store resolve; sem ela, o erro de rede da loja
            case .grupo: _estado = .failure(_mosSemLoja)
            }
            if case .success(let l, _) = _estado, let g = l.first?.subscription?.subscriptionGroupID,
               let s = try? await Product.SubscriptionInfo.status(for: g) {
                _atual = s.first { $0.state == .subscribed }.flatMap {
                    if case .verified(let t) = $0.transaction { return t.productID }
                    return nil
                }
            }
        }
    }

    @ViewBuilder
    internal func _botaoDePolitica(_ k: SubscriptionStorePolicyKind, _ titulo: String) -> some View {
        if let url = _ajustes.politicaURL[k] {
            Button(titulo) { _abre(url) }
                .foregroundStyle(_ajustes.politicaCor?.0 ?? AnyShapeStyle(Color.accentColor))
        } else if _ajustes.politicaDestino[k] != nil {
            Button(titulo) { _politica = k }
                .foregroundStyle(_ajustes.politicaCor?.1 ?? AnyShapeStyle(Color.accentColor))
        }
    }
}

internal struct _MOSPoliticaAberta: Identifiable {
    let tipo: SubscriptionStorePolicyKind
    var id: Int { tipo._n }
}

extension SubscriptionStoreView: @unchecked Sendable {}
