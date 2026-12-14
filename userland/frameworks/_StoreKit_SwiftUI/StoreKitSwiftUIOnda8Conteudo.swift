// mOS — _StoreKit_SwiftUI: o StoreContent (o conteúdo declarativo da SubscriptionStoreView), o construtor, as
// seções e grupos de opções, os estilos de grupo e os modificadores de StoreContent.
//
// Cada StoreContent se reduz a um IdentifiedStoreContent: a view de marketing que ele mostra, a lista de itens
// (seções e grupos, com o filtro de produtos, o cabeçalho, o rodapé e o rótulo) e os ajustes de ambiente dos
// modificadores. A SubscriptionStoreView(content:) junta tudo: monta as seções da configuração do estilo de
// controle com os itens, na ordem em que foram declarados, e aplica os ajustes à loja inteira.
public import Foundation
public import OpenSwiftUI
public import StoreKit

// MARK: - itens

/// uma seção ou um grupo declarado no StoreContent
internal struct _MOSItemDeLoja {
    var inclui: (Product) -> Bool
    var cabecalho: AnyView?
    var rodape: AnyView?
    /// para os conjuntos de grupos: a chave de cada produto e o rótulo de cada chave
    var agrupa: ((Product) -> AnyHashable, (AnyHashable) -> AnyView)?

    /// as seções deste item para os produtos ainda livres
    func secoes(_ livres: [Product]) -> [(AnyView?, [Product], AnyView?)] {
        let ps = livres.filter(inclui)
        guard let (chave, rotulo) = agrupa else { return [(cabecalho, ps, rodape)] }
        var ordem: [AnyHashable] = []
        var porChave: [AnyHashable: [Product]] = [:]
        for p in ps {
            let k = chave(p)
            if porChave[k] == nil { ordem.append(k) }
            porChave[k, default: []].append(p)
        }
        return ordem.map { (rotulo($0), porChave[$0] ?? [], nil) }
    }
}

extension _MOSLojaDeAssinaturas {
    /// as seções da configuração, item por item; os produtos que nenhum item pegou vão numa seção sem cabeçalho
    func _secoes(_ lista: [Product], opcao: (Product) -> SubscriptionStoreControlStyleConfiguration.Option)
        -> [SubscriptionStoreControlStyleConfiguration.Section] {
        var livres = lista
        var secoes: [SubscriptionStoreControlStyleConfiguration.Section] = []
        for item in _itens {
            for (cab, ps, rod) in item.secoes(livres) {
                let usados = Set(ps.map(\.id))
                livres.removeAll { usados.contains($0.id) }
                secoes.append(.init(id: .init(_n: secoes.count + 1), header: cab.map { .init(_v: $0) },
                                    options: ps.map(opcao), footer: rod.map { .init(_v: $0) }))
            }
        }
        if !livres.isEmpty || secoes.isEmpty {
            secoes.append(.init(id: .init(_n: 0), header: nil, options: livres.map(opcao), footer: nil))
        }
        return secoes
    }
}

// MARK: - StoreContent

public struct IdentifiedStoreContent<IdentifiedView> where IdentifiedView: View {
    internal var _view: IdentifiedView
    internal var _itens: [_MOSItemDeLoja]
    internal var _ambiente: (inout EnvironmentValues) -> Void

    internal init(_view: IdentifiedView, _itens: [_MOSItemDeLoja] = [],
                  _ambiente: @escaping (inout EnvironmentValues) -> Void = { _ in }) {
        self._view = _view
        self._itens = _itens
        self._ambiente = _ambiente
    }
}

@preconcurrency @MainActor
public protocol StoreContent {
    associatedtype Body: StoreContent
    @StoreContentBuilder @MainActor @preconcurrency var body: Self.Body { get }
    associatedtype _IdentifiedView: View
    @MainActor @preconcurrency var _identifiedContent: IdentifiedStoreContent<Self._IdentifiedView> { get }
}

extension StoreContent {
    /// um StoreContent do app vale o que o corpo dele vale
    @MainActor @preconcurrency
    public var _identifiedContent: IdentifiedStoreContent<some View> {
        body._identifiedContent
    }
}

extension Never: StoreContent {
    public typealias Body = Never
}

extension Optional: StoreContent where Wrapped: StoreContent {
    @MainActor @preconcurrency
    public var body: Never {
        // Optional é um conteúdo primitivo: o _identifiedContent abaixo o resolve sem passar pelo corpo
        return preconditionFailure("Optional<StoreContent>.body não é chamado")
    }
    public typealias Body = Never

    @MainActor @preconcurrency
    public var _identifiedContent: IdentifiedStoreContent<some View> {
        if let c = self?._identifiedContent {
            return IdentifiedStoreContent(_view: Optional<Wrapped._IdentifiedView>.some(c._view), _itens: c._itens,
                                          _ambiente: c._ambiente)
        }
        return IdentifiedStoreContent(_view: Optional<Wrapped._IdentifiedView>.none)
    }
}

extension _ConditionalContent: StoreContent where TrueContent: StoreContent, FalseContent: StoreContent {
    public typealias Body = Never

    @MainActor @preconcurrency
    public var body: Never {
        return preconditionFailure("_ConditionalContent<StoreContent>.body não é chamado")
    }

    @MainActor @preconcurrency
    public var _identifiedContent: IdentifiedStoreContent<some View> {
        typealias V = _ConditionalContent<TrueContent._IdentifiedView, FalseContent._IdentifiedView>
        switch storage {
        case .trueContent(let t):
            let c = t._identifiedContent
            return IdentifiedStoreContent(_view: V(_storage: .trueContent(c._view)), _itens: c._itens, _ambiente: c._ambiente)
        case .falseContent(let f):
            let c = f._identifiedContent
            return IdentifiedStoreContent(_view: V(_storage: .falseContent(c._view)), _itens: c._itens, _ambiente: c._ambiente)
        }
    }
}

@MainActor @preconcurrency
public struct TupleStoreContent<each Content>: StoreContent where repeat each Content: StoreContent {
    internal let _conteudo: (repeat each Content)

    nonisolated internal init(_ c: (repeat each Content)) { _conteudo = c }

    @MainActor @preconcurrency
    public var body: Never {
        return preconditionFailure("TupleStoreContent.body não é chamado")
    }

    @MainActor @preconcurrency
    public var _identifiedContent: IdentifiedStoreContent<TupleView<(repeat (each Content)._IdentifiedView)>> {
        var itens: [_MOSItemDeLoja] = []
        var ambientes: [(inout EnvironmentValues) -> Void] = []
        func junta<C: StoreContent>(_ c: C) -> C._IdentifiedView {
            let i = c._identifiedContent
            itens += i._itens
            ambientes.append(i._ambiente)
            return i._view
        }
        let vistas = (repeat junta(each _conteudo))
        let todos = ambientes
        return IdentifiedStoreContent(_view: TupleView(vistas), _itens: itens,
                                      _ambiente: { e in for a in todos { a(&e) } })
    }

    public typealias Body = Never
    public typealias _IdentifiedView = TupleView<(repeat (each Content)._IdentifiedView)>
}

extension TupleStoreContent: @unchecked Sendable {}

@resultBuilder
public struct StoreContentBuilder {
    public static func buildBlock<each Content>(_ content: repeat each Content) -> TupleStoreContent<repeat each Content>
        where repeat each Content: StoreContent {
        TupleStoreContent((repeat each content))
    }

    public static func buildExpression<Content>(_ content: Content) -> some StoreContent where Content: StoreContent {
        content
    }

    public static func buildIf<Content>(_ section: Content?) -> Content? where Content: StoreContent {
        section
    }

    public static func buildEither<TrueContent, FalseContent>(first: TrueContent) -> _ConditionalContent<TrueContent, FalseContent>
        where TrueContent: StoreContent, FalseContent: StoreContent {
        _ConditionalContent(_storage: .trueContent(first))
    }

    public static func buildEither<TrueContent, FalseContent>(second: FalseContent) -> _ConditionalContent<TrueContent, FalseContent>
        where TrueContent: StoreContent, FalseContent: StoreContent {
        _ConditionalContent(_storage: .falseContent(second))
    }

    public static func buildLimitedAvailability(_ content: any StoreContent) -> some StoreContent {
        _MOSConteudoApagado(content)
    }
}

/// um StoreContent sem o tipo (para o buildLimitedAvailability)
internal struct _MOSConteudoApagado: StoreContent {
    let conteudo: any StoreContent

    nonisolated init(_ c: any StoreContent) { conteudo = c }

    var body: Never { return preconditionFailure("_MOSConteudoApagado.body não é chamado") }

    var _identifiedContent: IdentifiedStoreContent<AnyView> {
        func abre<C: StoreContent>(_ c: C) -> IdentifiedStoreContent<AnyView> {
            let i = c._identifiedContent
            return IdentifiedStoreContent(_view: AnyView(i._view), _itens: i._itens, _ambiente: i._ambiente)
        }
        return abre(conteudo)
    }
}

/// um StoreContent com ajustes de ambiente a mais (os modificadores de StoreContent)
internal struct _MOSConteudoAjustado<C: StoreContent>: StoreContent {
    let conteudo: C
    let ajuste: (inout EnvironmentValues) -> Void

    var body: Never { return preconditionFailure("_MOSConteudoAjustado.body não é chamado") }

    var _identifiedContent: IdentifiedStoreContent<C._IdentifiedView> {
        var i = conteudo._identifiedContent
        let antes = i._ambiente
        let ajuste = self.ajuste
        i._ambiente = { e in antes(&e); ajuste(&e) }
        return i
    }
}

extension StoreContent {
    nonisolated internal func _mosAjusta(_ f: @escaping (inout EnvironmentValues) -> Void) -> _MOSConteudoAjustado<Self> {
        _MOSConteudoAjustado(conteudo: self, ajuste: f)
    }
}

// MARK: - SubscriptionStoreView com StoreContent

@MainActor @preconcurrency
public struct SubscriptionStoreContentView<Content>: View where Content: StoreContent {
    internal let _conteudo: Content

    /// o marketing das seções e grupos, na ordem declarada
    @MainActor @preconcurrency
    public var body: some View {
        let i = _conteudo._identifiedContent
        return VStack(spacing: 8) { i._view }
    }
}

extension SubscriptionStoreContentView: @unchecked Sendable {}

extension SubscriptionStoreView {
    nonisolated public init<C>(groupID: String, visibleRelationships: Product.SubscriptionRelationship = .all,
                               @StoreContentBuilder content: () -> C)
        where Content == SubscriptionStoreContentView<C>, C: StoreContent {
        self.init(fonte: .grupo(groupID, visibleRelationships), conteudo: content())
    }

    nonisolated public init<C>(subscriptions: some Collection<Product>, @StoreContentBuilder content: () -> C)
        where Content == SubscriptionStoreContentView<C>, C: StoreContent {
        self.init(fonte: .produtos(Array(subscriptions)), conteudo: content())
    }

    nonisolated public init<C>(productIDs: some Collection<Product.ID>, @StoreContentBuilder content: () -> C)
        where Content == SubscriptionStoreContentView<C>, C: StoreContent {
        self.init(fonte: .ids(Array(productIDs)), conteudo: content())
    }

    nonisolated internal init<C>(fonte: _MOSFonteDasAssinaturas, conteudo: C)
        where Content == SubscriptionStoreContentView<C>, C: StoreContent {
        // o conteúdo é resolvido no corpo (no ator principal); aqui só a view de marketing e o adiamento
        let caixa = _MOSCaixaDeConteudo(conteudo)
        self.init(fonte: fonte, marketing: SubscriptionStoreContentView(_conteudo: conteudo),
                  itens: [], ambiente: { e in caixa.ambiente(&e) }, itensAdiados: { caixa.itens() })
    }
}

/// guarda o StoreContent até o corpo da loja pedir os itens e os ajustes (no ator principal)
internal final class _MOSCaixaDeConteudo: @unchecked Sendable {
    private let resolve: @MainActor () -> IdentifiedStoreContent<AnyView>
    private var resolvido: IdentifiedStoreContent<AnyView>?

    init<C: StoreContent>(_ c: C) {
        resolve = {
            let i = c._identifiedContent
            return IdentifiedStoreContent(_view: AnyView(i._view), _itens: i._itens, _ambiente: i._ambiente)
        }
    }

    @MainActor func conteudo() -> IdentifiedStoreContent<AnyView> {
        if let r = resolvido { return r }
        let r = resolve()
        resolvido = r
        return r
    }

    @MainActor func itens() -> [_MOSItemDeLoja] { conteudo()._itens }

    func ambiente(_ e: inout EnvironmentValues) {
        MainActor.assumeIsolated { conteudo()._ambiente(&e) }
    }
}

// MARK: - seções

@MainActor @preconcurrency
public struct SubscriptionOptionSection<Header, Content, Footer>: StoreContent
    where Header: View, Content: StoreContent, Footer: View {
    internal let _inclui: (Product) -> Bool
    internal let _cabecalho: Header
    internal let _rodape: Footer

    @MainActor @preconcurrency
    public var body: Never { return preconditionFailure("SubscriptionOptionSection.body não é chamado") }

    @MainActor @preconcurrency
    public var _identifiedContent: IdentifiedStoreContent<some View> {
        IdentifiedStoreContent(_view: EmptyView(),
                               _itens: [_MOSItemDeLoja(inclui: _inclui, cabecalho: AnyView(_cabecalho),
                                                       rodape: AnyView(_rodape), agrupa: nil)])
    }

    public typealias Body = Never
}

extension SubscriptionOptionSection where Content == Never {
    @MainActor @preconcurrency
    public init(isIncluded: @escaping (Product) -> Bool, @ViewBuilder header: () -> Header = EmptyView.init,
                @ViewBuilder footer: () -> Footer = EmptyView.init) {
        _inclui = isIncluded
        _cabecalho = header()
        _rodape = footer()
    }
}

extension SubscriptionOptionSection where Header == Text, Content == Never {
    @MainActor @preconcurrency
    public init(_ title: LocalizedStringKey, isIncluded: @escaping (Product) -> Bool,
                @ViewBuilder footer: () -> Footer = EmptyView.init) {
        _inclui = isIncluded
        _cabecalho = Text(title)
        _rodape = footer()
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ title: some StringProtocol, isIncluded: @escaping (Product) -> Bool,
                @ViewBuilder footer: () -> Footer = EmptyView.init) {
        _inclui = isIncluded
        _cabecalho = Text(title)
        _rodape = footer()
    }
}

extension SubscriptionOptionSection: @unchecked Sendable {}

// MARK: - grupos

@MainActor @preconcurrency
public struct AutomaticSubscriptionOptionGroupLabel: View {
    internal let _titulo: String

    @MainActor @preconcurrency
    public var body: some View { Text(_titulo).font(.headline) }
}

extension AutomaticSubscriptionOptionGroupLabel: Sendable {}

/// o rótulo automático de um grupo pelos produtos que ele inclui: o período da primeira assinatura
internal func _mosRotuloDoPeriodo(_ p: Product.SubscriptionPeriod?) -> String {
    guard let p else { return "Assinaturas" }
    switch p.unit {
    case .day: return p.value == 1 ? "Diária" : "A cada \(p.value) dias"
    case .week: return p.value == 1 ? "Semanal" : "A cada \(p.value) semanas"
    case .month: return p.value == 1 ? "Mensal" : "A cada \(p.value) meses"
    default: return p.value == 1 ? "Anual" : "A cada \(p.value) anos"
    }
}

@MainActor @preconcurrency
public struct SubscriptionOptionGroup<Content, Label, MarketingContent>: StoreContent
    where Content: StoreContent, Label: View, MarketingContent: View {
    internal let _inclui: ((Product) -> Bool)?
    internal let _conteudo: Content?
    internal let _rotulo: Label
    internal let _marketing: MarketingContent

    @MainActor @preconcurrency
    public init(isIncluded: @escaping (Product) -> Bool, @ViewBuilder label: () -> Label,
                @ViewBuilder marketingContent: () -> MarketingContent) where Content == Never {
        _inclui = isIncluded
        _conteudo = nil
        _rotulo = label()
        _marketing = marketingContent()
    }

    @MainActor @preconcurrency
    public init(@StoreContentBuilder content: () -> Content, @ViewBuilder label: () -> Label,
                @ViewBuilder marketingContent: () -> MarketingContent) {
        _inclui = nil
        _conteudo = content()
        _rotulo = label()
        _marketing = marketingContent()
    }

    @MainActor @preconcurrency
    public var body: Never { return preconditionFailure("SubscriptionOptionGroup.body não é chamado") }

    /// o grupo vira um item com o rótulo de cabeçalho; com conteúdo, as seções de dentro ganham o rótulo do
    /// grupo quando não têm cabeçalho próprio
    @MainActor @preconcurrency
    public var _identifiedContent: IdentifiedStoreContent<some View> {
        let rotulo = AnyView(_rotulo)
        var itens: [_MOSItemDeLoja] = []
        var ambiente: (inout EnvironmentValues) -> Void = { _ in }
        if let inclui = _inclui {
            itens = [_MOSItemDeLoja(inclui: inclui, cabecalho: rotulo, rodape: nil, agrupa: nil)]
        } else if let c = _conteudo?._identifiedContent {
            itens = c._itens.map { var i = $0; if i.cabecalho == nil { i.cabecalho = rotulo }; return i }
            ambiente = c._ambiente
        }
        return IdentifiedStoreContent(_view: _marketing, _itens: itens, _ambiente: ambiente)
    }

    public typealias Body = Never
}

extension SubscriptionOptionGroup where MarketingContent == AutomaticSubscriptionStoreMarketingContent {
    @MainActor @preconcurrency
    public init(isIncluded: @escaping (Product) -> Bool, @ViewBuilder label: () -> Label) where Content == Never {
        self.init(isIncluded: isIncluded, label: label, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }

    @MainActor @preconcurrency
    public init(@StoreContentBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.init(content: content, label: label, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }
}

extension SubscriptionOptionGroup where Label == AutomaticSubscriptionOptionGroupLabel {
    @MainActor @preconcurrency
    public init(isIncluded: @escaping (Product) -> Bool, @ViewBuilder marketingContent: () -> MarketingContent)
        where Content == Never {
        self.init(isIncluded: isIncluded, label: { AutomaticSubscriptionOptionGroupLabel(_titulo: "Assinaturas") },
                  marketingContent: marketingContent)
    }

    @MainActor @preconcurrency
    public init(@StoreContentBuilder content: () -> Content, @ViewBuilder marketingContent: () -> MarketingContent) {
        self.init(content: content, label: { AutomaticSubscriptionOptionGroupLabel(_titulo: "Assinaturas") },
                  marketingContent: marketingContent)
    }
}

extension SubscriptionOptionGroup where Label == AutomaticSubscriptionOptionGroupLabel,
    MarketingContent == AutomaticSubscriptionStoreMarketingContent {
    @MainActor @preconcurrency
    public init(isIncluded: @escaping (Product) -> Bool) where Content == Never {
        self.init(isIncluded: isIncluded, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }

    @MainActor @preconcurrency
    public init(@StoreContentBuilder content: () -> Content) {
        self.init(content: content, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }
}

extension SubscriptionOptionGroup where Label == Text {
    @MainActor @preconcurrency
    public init(_ label: LocalizedStringKey, isIncluded: @escaping (Product) -> Bool,
                @ViewBuilder marketingContent: () -> MarketingContent) where Content == Never {
        self.init(isIncluded: isIncluded, label: { Text(label) }, marketingContent: marketingContent)
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ label: some StringProtocol, isIncluded: @escaping (Product) -> Bool,
                @ViewBuilder marketingContent: () -> MarketingContent) where Content == Never {
        let t = Text(label)
        self.init(isIncluded: isIncluded, label: { t }, marketingContent: marketingContent)
    }

    @MainActor @preconcurrency
    public init(_ label: LocalizedStringKey, @StoreContentBuilder content: () -> Content,
                @ViewBuilder marketingContent: () -> MarketingContent) {
        self.init(content: content, label: { Text(label) }, marketingContent: marketingContent)
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ label: some StringProtocol, @StoreContentBuilder content: () -> Content,
                @ViewBuilder marketingContent: () -> MarketingContent) {
        let t = Text(label)
        self.init(content: content, label: { t }, marketingContent: marketingContent)
    }
}

extension SubscriptionOptionGroup where Label == Text, MarketingContent == AutomaticSubscriptionStoreMarketingContent {
    @MainActor @preconcurrency
    public init(_ label: LocalizedStringKey, isIncluded: @escaping (Product) -> Bool) where Content == Never {
        self.init(label, isIncluded: isIncluded, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ label: some StringProtocol, isIncluded: @escaping (Product) -> Bool) where Content == Never {
        self.init(label, isIncluded: isIncluded, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }

    @MainActor @preconcurrency
    public init(_ label: LocalizedStringKey, @StoreContentBuilder content: () -> Content) {
        self.init(label, content: content, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }

    @_disfavoredOverload @MainActor @preconcurrency
    public init(_ label: some StringProtocol, @StoreContentBuilder content: () -> Content) {
        self.init(label, content: content, marketingContent: { AutomaticSubscriptionStoreMarketingContent() })
    }
}

extension SubscriptionOptionGroup: @unchecked Sendable {}

@MainActor @preconcurrency
public struct SubscriptionOptionGroupSet<GroupID, Label, MarketingContent>: StoreContent
    where GroupID: Hashable, Label: View, MarketingContent: View {
    internal let _chave: (Product) -> GroupID
    internal let _rotulo: (GroupID) -> Label
    internal let _marketing: (GroupID) -> MarketingContent

    @MainActor @preconcurrency
    public init(idType: GroupID.Type = GroupID.self, groupedBy transform: @escaping (Product) -> GroupID,
                @ViewBuilder label: @escaping (GroupID) -> Label,
                @ViewBuilder marketingContent: @escaping (GroupID) -> MarketingContent) {
        _chave = transform
        _rotulo = label
        _marketing = marketingContent
    }

    @MainActor @preconcurrency
    public init(idType: GroupID.Type = GroupID.self, groupedBy transform: @escaping (Product) -> GroupID,
                @ViewBuilder label: @escaping (GroupID) -> Label)
        where MarketingContent == AutomaticSubscriptionStoreMarketingContent {
        self.init(idType: idType, groupedBy: transform, label: label,
                  marketingContent: { _ in AutomaticSubscriptionStoreMarketingContent() })
    }

    @MainActor @preconcurrency
    public var body: Never { return preconditionFailure("SubscriptionOptionGroupSet.body não é chamado") }

    /// um grupo por chave, na ordem em que as chaves aparecem nos produtos
    @MainActor @preconcurrency
    public var _identifiedContent: IdentifiedStoreContent<some View> {
        let chave = _chave
        let rotulo = _rotulo
        let item = _MOSItemDeLoja(inclui: { _ in true }, cabecalho: nil, rodape: nil,
                                  agrupa: ({ AnyHashable(chave($0)) },
                                           { k in (k.base as? GroupID).map { AnyView(rotulo($0)) } ?? AnyView(EmptyView()) }))
        return IdentifiedStoreContent(_view: EmptyView(), _itens: [item])
    }

    public typealias Body = Never
}

extension SubscriptionOptionGroupSet: @unchecked Sendable {}

@MainActor @preconcurrency
public struct SubscriptionPeriodGroupSet<Label, MarketingContent>: StoreContent where Label: View, MarketingContent: View {
    internal let _marketing: (Product.SubscriptionPeriod?) -> MarketingContent
    internal let _rotulo: (Product.SubscriptionPeriod?) -> Label

    @MainActor @preconcurrency
    public init(@ViewBuilder marketingContent: @escaping (Product.SubscriptionPeriod?) -> MarketingContent,
                @ViewBuilder label: @escaping (Product.SubscriptionPeriod?) -> Label) {
        _marketing = marketingContent
        _rotulo = label
    }

    @MainActor @preconcurrency
    public init(@ViewBuilder marketingContent: @escaping (Product.SubscriptionPeriod?) -> MarketingContent)
        where Label == AutomaticSubscriptionOptionGroupLabel {
        self.init(marketingContent: marketingContent,
                  label: { AutomaticSubscriptionOptionGroupLabel(_titulo: _mosRotuloDoPeriodo($0)) })
    }

    @MainActor @preconcurrency
    public init() where Label == AutomaticSubscriptionOptionGroupLabel, MarketingContent == AutomaticSubscriptionStoreMarketingContent {
        self.init(marketingContent: { _ in AutomaticSubscriptionStoreMarketingContent() })
    }

    /// os grupos pelo período de renovação de cada assinatura
    @MainActor @preconcurrency
    public var body: some StoreContent {
        SubscriptionOptionGroupSet(idType: Optional<Product.SubscriptionPeriod>.self,
                                   groupedBy: { $0.subscription?.subscriptionPeriod },
                                   label: _rotulo, marketingContent: _marketing)
    }
}

extension SubscriptionPeriodGroupSet: @unchecked Sendable {}

// MARK: - estilos de grupo

public struct SubscriptionOptionGroupStyleOutput {
    /// 0 = automático, 1 = abas, 2 = links
    internal var _forma = 0
    internal init() {}
}

public protocol SubscriptionOptionGroupStyle {
    func _transformStyle(_ style: inout SubscriptionOptionGroupStyleOutput)
}

public struct AutomaticSubscriptionOptionGroupStyle: SubscriptionOptionGroupStyle {
    public init() {}
    public func _transformStyle(_ style: inout SubscriptionOptionGroupStyleOutput) { style._forma = 0 }
}

extension SubscriptionOptionGroupStyle where Self == AutomaticSubscriptionOptionGroupStyle {
    public static var automatic: AutomaticSubscriptionOptionGroupStyle { AutomaticSubscriptionOptionGroupStyle() }
}

public struct TabsSubscriptionOptionGroupStyle: SubscriptionOptionGroupStyle {
    public init() {}
    public func _transformStyle(_ style: inout SubscriptionOptionGroupStyleOutput) { style._forma = 1 }
}

extension SubscriptionOptionGroupStyle where Self == TabsSubscriptionOptionGroupStyle {
    public static var tabs: TabsSubscriptionOptionGroupStyle { TabsSubscriptionOptionGroupStyle() }
}

public struct LinksSubscriptionOptionGroupStyle: SubscriptionOptionGroupStyle {
    public init() {}
    public func _transformStyle(_ style: inout SubscriptionOptionGroupStyleOutput) { style._forma = 2 }
}

extension SubscriptionOptionGroupStyle where Self == LinksSubscriptionOptionGroupStyle {
    public static var links: LinksSubscriptionOptionGroupStyle { LinksSubscriptionOptionGroupStyle() }
}

extension View {
    nonisolated public func subscriptionStoreOptionGroupStyle(_ style: some SubscriptionOptionGroupStyle) -> some View {
        transformEnvironment(\._mosLoja) { style._transformStyle(&$0.estiloDosGrupos) }
    }
}

// MARK: - modificadores de StoreContent

extension StoreContent {
    nonisolated public func storeButton(_ visibility: Visibility, for buttonKinds: StoreButtonKind...) -> some StoreContent {
        let tipos = buttonKinds
        return _mosAjusta { e in for k in tipos { e._mosBotoesDaLoja[k._n] = visibility } }
    }

    nonisolated public func subscriptionStoreControlStyle<S>(_ style: S, placement: S.Placement = .automatic) -> some StoreContent
        where S: SubscriptionStoreControlStyle {
        let apagado = _MOSEstiloDeControleApagado(style, posicao: placement.rawValue)
        return _mosAjusta { $0._mosLoja.estilo = apagado }
    }

    nonisolated public func subscriptionStoreControlBackground(_ backgroundStyle: some ShapeStyle) -> some StoreContent {
        let f = AnyShapeStyle(backgroundStyle)
        return _mosAjusta { $0._mosLoja.fundoDoControle = f }
    }

    nonisolated public func subscriptionStoreControlBackground(_ backgroundStyle: SubscriptionStoreControlBackground) -> some StoreContent {
        _mosAjusta {
            $0._mosLoja.fundoDoControle = nil
            $0._mosLoja.fundoAutomatico = backgroundStyle._n
        }
    }

    nonisolated public func subscriptionStorePickerItemBackground(_ backgroundStyle: some ShapeStyle) -> some StoreContent {
        let f = AnyShapeStyle(backgroundStyle)
        return _mosAjusta { $0._mosLoja.fundoDoItem = f }
    }

    nonisolated public func subscriptionStorePickerItemBackground(_ backgroundStyle: some ShapeStyle, in shape: some Shape) -> some StoreContent {
        let f = AnyShapeStyle(backgroundStyle)
        let forma = AnyShape(shape)
        return _mosAjusta {
            $0._mosLoja.fundoDoItem = f
            $0._mosLoja.formaDoItem = forma
        }
    }

    @MainActor @preconcurrency
    public func subscriptionStoreOptionGroupStyle(_ style: some SubscriptionOptionGroupStyle) -> some StoreContent {
        var saida = SubscriptionOptionGroupStyleOutput()
        style._transformStyle(&saida)
        let pronta = saida
        return _mosAjusta { $0._mosLoja.estiloDosGrupos = pronta }
    }

    @MainActor @preconcurrency
    public func productDescription(_ visibility: Visibility) -> some StoreContent {
        _mosAjusta { $0._mosDescricao = visibility }
    }

    nonisolated public func subscriptionStoreButtonLabel(_ label: SubscriptionStoreButtonLabel) -> some StoreContent {
        _mosAjusta { $0._mosLoja.rotulo = label }
    }
}
