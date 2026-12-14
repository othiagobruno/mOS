// mOS — a família Tab do SwiftUI (macOS 15): TabContent, Tab, TabSection, TabContentBuilder, _TupleTabContent,
// AnyTabContent, DefaultTabLabel, TabRole, o TabView com TabContent e os modificadores de aba.
//
// Cada aba vira, na hora em que o construtor roda, a página `content.tabItem { label }` da TabView do mOS: o rótulo
// entra na barra de abas e o valor da aba (`Tab(value:)`) entra na lista de valores, que liga a seleção tipada.
// Ficam guardados e sem efeito na barra: papel (role), posição (tabPlacement, pinned, sidebarOnly), personalização,
// visibilidade por posição e ações de seção, porque a barra do mOS é uma fila simples de rótulos, sem barra lateral.
public import Foundation
public import OpenSwiftUICore
public import CoreTransferable

// MARK: - registro das abas

/// Os valores das abas da TabView que está sendo montada, na ordem em que os rótulos entram na barra.
enum _MOSTabValores {
    nonisolated(unsafe) static var pilha: [[AnyHashable?]] = []
}

/// A página de uma aba: registra o rótulo (pelo tabItem) e o valor na TabView em montagem.
func _mosPaginaDeAba<C: View, L: View>(valor: AnyHashable?, conteudo: C, rotulo: () -> L) -> some View {
    if !_MOSTabValores.pilha.isEmpty { _MOSTabValores.pilha[_MOSTabValores.pilha.count - 1].append(valor) }
    return conteudo.tabItem(rotulo)
}

// MARK: - TabContent

/// O conteúdo de uma TabView feita de abas.
@available(macOS 15.0, *)
@MainActor @preconcurrency
public protocol TabContent<TabValue> {
    associatedtype TabValue: Hashable where Self.TabValue == Self.Body.TabValue
    associatedtype _IdentifiedView: View = _TabContentBodyAdaptor<Self>
    @MainActor @preconcurrency var _identifiedView: Self._IdentifiedView { get }
    associatedtype Body: TabContent
    @TabContentBuilder<Self.TabValue> @MainActor @preconcurrency var body: Self.Body { get }
}

@available(macOS 15.0, *)
extension TabContent where Self._IdentifiedView == _TabContentBodyAdaptor<Self> {
    @MainActor @preconcurrency public var _identifiedView: _TabContentBodyAdaptor<Self> { _TabContentBodyAdaptor(conteudo: body._identifiedView) }
}

/// A view de um TabContent escrito pelo app com `body`: é a view do corpo dele.
@available(macOS 15.0, *)
public struct _TabContentBodyAdaptor<C>: View where C: TabContent {
    let conteudo: C.Body._IdentifiedView
    nonisolated public var body: C.Body._IdentifiedView { conteudo }
}

// MARK: - construtor

@available(macOS 15.0, *)
@resultBuilder
public struct TabContentBuilder<TabValue> where TabValue: Hashable {
    /// O conteúdo de uma TabView feita de abas, como view.
    public struct Content<C>: View where C: TabContent {
        let view: C._IdentifiedView
        init(_ c: C) { view = c._identifiedView }
        nonisolated public var body: some View { view }
    }

    @_alwaysEmitIntoClient
    public static func buildExpression(_ content: some TabContent<TabValue>) -> some TabContent<TabValue> { content }
    @_alwaysEmitIntoClient
    public static func buildBlock(_ content: some TabContent<TabValue>) -> some TabContent<TabValue> { content }
    @_alwaysEmitIntoClient
    public static func buildIf(_ content: (some TabContent<TabValue>)?) -> (some TabContent<TabValue>)? { content }
    @_alwaysEmitIntoClient
    public static func buildEither<T, F>(first: T) -> _ConditionalContent<T, F>
        where TabValue == T.TabValue, T: TabContent, F: TabContent, T.TabValue == F.TabValue { .init(storage: .trueContent(first)) }
    @_alwaysEmitIntoClient
    public static func buildEither<T, F>(second: F) -> _ConditionalContent<T, F>
        where TabValue == T.TabValue, T: TabContent, F: TabContent, T.TabValue == F.TabValue { .init(storage: .falseContent(second)) }
    @_alwaysEmitIntoClient
    public static func buildLimitedAvailability<T>(_ content: T) -> AnyTabContent<T.TabValue> where T: TabContent { AnyTabContent(content) }
}

@available(macOS 15.0, *)
extension TabContentBuilder {
    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1>(_ c0: C0, _ c1: C1) -> some TabContent<TabValue>
        where TabValue == C0.TabValue, C0: TabContent, C1: TabContent, C0.TabValue == C1.TabValue {
        _TupleTabContent<TabValue, (C0._IdentifiedView, C1._IdentifiedView)>((c0._identifiedView, c1._identifiedView))
    }
    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2>(_ c0: C0, _ c1: C1, _ c2: C2) -> some TabContent<TabValue>
        where TabValue == C0.TabValue, C0: TabContent, C1: TabContent, C2: TabContent, C0.TabValue == C1.TabValue, C1.TabValue == C2.TabValue {
        _TupleTabContent<TabValue, (C0._IdentifiedView, C1._IdentifiedView, C2._IdentifiedView)>(
            (c0._identifiedView, c1._identifiedView, c2._identifiedView))
    }
    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3) -> some TabContent<TabValue>
        where TabValue == C0.TabValue, C0: TabContent, C1: TabContent, C2: TabContent, C3: TabContent,
              C0.TabValue == C1.TabValue, C1.TabValue == C2.TabValue, C2.TabValue == C3.TabValue {
        _TupleTabContent<TabValue, (C0._IdentifiedView, C1._IdentifiedView, C2._IdentifiedView, C3._IdentifiedView)>(
            (c0._identifiedView, c1._identifiedView, c2._identifiedView, c3._identifiedView))
    }
    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4) -> some TabContent<TabValue>
        where TabValue == C0.TabValue, C0: TabContent, C1: TabContent, C2: TabContent, C3: TabContent, C4: TabContent,
              C0.TabValue == C1.TabValue, C1.TabValue == C2.TabValue, C2.TabValue == C3.TabValue, C3.TabValue == C4.TabValue {
        _TupleTabContent<TabValue, (C0._IdentifiedView, C1._IdentifiedView, C2._IdentifiedView, C3._IdentifiedView, C4._IdentifiedView)>(
            (c0._identifiedView, c1._identifiedView, c2._identifiedView, c3._identifiedView, c4._identifiedView))
    }
    @_alwaysEmitIntoClient
    public static func buildBlock<C0, C1, C2, C3, C4, C5>(_ c0: C0, _ c1: C1, _ c2: C2, _ c3: C3, _ c4: C4, _ c5: C5) -> some TabContent<TabValue>
        where TabValue == C0.TabValue, C0: TabContent, C1: TabContent, C2: TabContent, C3: TabContent, C4: TabContent, C5: TabContent,
              C0.TabValue == C1.TabValue, C1.TabValue == C2.TabValue, C2.TabValue == C3.TabValue, C3.TabValue == C4.TabValue,
              C4.TabValue == C5.TabValue {
        _TupleTabContent<TabValue, (C0._IdentifiedView, C1._IdentifiedView, C2._IdentifiedView, C3._IdentifiedView, C4._IdentifiedView,
                                    C5._IdentifiedView)>(
            (c0._identifiedView, c1._identifiedView, c2._identifiedView, c3._identifiedView, c4._identifiedView, c5._identifiedView))
    }
}

/// Várias abas seguidas.
@available(macOS 15.0, *)
@usableFromInline
@frozen @MainActor @preconcurrency
struct _TupleTabContent<T, U>: TabContent where T: Hashable {
    @usableFromInline
    typealias TabValue = T
    @usableFromInline @MainActor @preconcurrency let _identifiedView: TupleView<U>
    @inlinable @MainActor @preconcurrency init(_ content: U) { _identifiedView = .init(content) }
    @usableFromInline @MainActor @preconcurrency var body: _TupleTabContent<T, U> { return self }
}

@available(macOS 15.0, *)
extension _ConditionalContent: TabContent where TrueContent: TabContent, FalseContent: TabContent,
                                                TrueContent.TabValue == FalseContent.TabValue {
    public typealias TabValue = TrueContent.TabValue
    @usableFromInline
    init(storage: _ConditionalContent<TrueContent, FalseContent>.Storage) { self.init(__storage: storage) }
    @MainActor @preconcurrency public var _identifiedView: _ConditionalContent<TrueContent._IdentifiedView, FalseContent._IdentifiedView> {
        switch storage {
        case .trueContent(let t): return .init(__storage: .trueContent(t._identifiedView))
        case .falseContent(let f): return .init(__storage: .falseContent(f._identifiedView))
        }
    }
    @MainActor @preconcurrency public var body: _ConditionalContent<TrueContent, FalseContent> { return self }
}

@available(macOS 15.0, *)
extension Optional: TabContent where Wrapped: TabContent {
    public typealias TabValue = Wrapped.TabValue
    @inlinable @MainActor @preconcurrency public var _identifiedView: Wrapped._IdentifiedView? { self.map { $0._identifiedView } }
    @MainActor @preconcurrency public var body: Optional<Wrapped> { return self }
}

/// Um TabContent com o tipo apagado.
@available(macOS 15.0, *)
public struct AnyTabContent<SelectionValue>: TabContent where SelectionValue: Hashable {
    public typealias TabValue = SelectionValue
    let view: AnyView
    nonisolated public init<T>(_ tabContent: T) where SelectionValue == T.TabValue, T: TabContent {
        view = MainActor.assumeIsolated { AnyView(tabContent._identifiedView) }
    }
    nonisolated public var _identifiedView: AnyView { view }
    public var body: AnyTabContent<SelectionValue> { return self }
}

// MARK: - Tab

/// O papel de uma aba (busca, destaque). Guardado; a barra do mOS desenha todas iguais.
@available(macOS 15.0, *)
public struct TabRole: Hashable, Sendable {
    let codigo: Int
    public static var search: TabRole { TabRole(codigo: 1) }
    @available(macOS 26.0, *)
    public static var prominent: TabRole { TabRole(codigo: 2) }
}

/// O rótulo padrão de uma aba: o título e a imagem que o init da aba recebeu.
@available(macOS 15.0, *)
public struct DefaultTabLabel: View {
    let titulo: Text?
    let imagem: Image?
    init(titulo: Text?, imagem: Image?) {
        self.titulo = titulo
        self.imagem = imagem
    }
    nonisolated public var body: some View {
        HStack(spacing: 4) {
            if let imagem { imagem }
            if let titulo { titulo }
        }
    }
}

/// Uma aba de uma TabView.
@available(macOS 15.0, *)
public struct Tab<Value, Content, Label> {
    let valor: AnyHashable?
    let papel: TabRole?
    let conteudo: Content
    let rotulo: Label
    /// A posição da aba na barra da TabView em montagem, tomada aqui no init: os inits rodam na ordem da árvore, e o
    /// `_identifiedView` não (uma TabSection avalia as abas dela antes de o buildBlock de fora pedir a primeira aba).
    /// -1 quando a aba nasce fora de uma montagem (no `body` de um TabContent do app, avaliado depois).
    let indice: Int
    init(_mosValor valor: AnyHashable?, papel: TabRole?, conteudo: Content, rotulo: Label) {
        self.valor = valor
        self.papel = papel
        self.conteudo = conteudo
        self.rotulo = rotulo
        if let build = MOSTabBuild.stack.last, let r = rotulo as? any View {
            indice = build.take()
            build.labels.append(AnyView(r))
            if !_MOSTabValores.pilha.isEmpty { _MOSTabValores.pilha[_MOSTabValores.pilha.count - 1].append(valor) }
        } else {
            indice = -1
        }
    }
}

@available(macOS 15.0, *)
extension Tab: TabContent where Value: Hashable, Content: View, Label: View {
    public typealias TabValue = Value

    @MainActor @preconcurrency public var _identifiedView: some View {
        if indice >= 0 { return AnyView(MOSTabPage(index: indice, content: conteudo)) }
        return AnyView(_mosPaginaDeAba(valor: valor, conteudo: conteudo) { rotulo })
    }
    @MainActor @preconcurrency public var body: Tab<Value, Content, Label> { return self }
}

@available(macOS 15.0, *)
func _mosRotulo(_ t: Text?, imagem: String? = nil, sistema: String? = nil) -> DefaultTabLabel {
    DefaultTabLabel(titulo: t, imagem: imagem.map { Image($0) } ?? sistema.map { Image(systemName: $0) })
}

@available(macOS 15.0, *)
func _mosTexto(_ r: LocalizedStringResource) -> Text { Text(verbatim: String(localized: r)) }

@available(macOS 15.0, *)
extension Tab where Value: Hashable, Content: View, Label: View {
    // título em String, imagem do bundle
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, image: String, value: Value, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(title), imagem: image))
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, image: String, value: Value, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(title), imagem: image))
    }
    @_disfavoredOverload
    nonisolated public init<S, T>(_ title: S, image: String, value: T, @ViewBuilder content: () -> Content)
        where Value == T?, Label == DefaultTabLabel, S: StringProtocol, T: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(title), imagem: image))
    }
    @_disfavoredOverload
    nonisolated public init<S, T>(_ title: S, image: String, value: T, role: TabRole?, @ViewBuilder content: () -> Content)
        where Value == T?, Label == DefaultTabLabel, S: StringProtocol, T: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(title), imagem: image))
    }
    // chave localizada e recurso, imagem do bundle
    nonisolated public init(_ titleKey: LocalizedStringKey, image: String, value: Value, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), imagem: image))
    }
    @_disfavoredOverload
    nonisolated public init(_ titleResource: LocalizedStringResource, image: String, value: Value, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), imagem: image))
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, image: String, value: Value, role: TabRole?,
                            @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), imagem: image))
    }
    @_disfavoredOverload
    nonisolated public init(_ titleResource: LocalizedStringResource, image: String, value: Value, role: TabRole?,
                            @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), imagem: image))
    }
    nonisolated public init<T>(_ titleKey: LocalizedStringKey, image: String, value: T, @ViewBuilder content: () -> Content)
        where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), imagem: image))
    }
    @_disfavoredOverload
    nonisolated public init<T>(_ titleResource: LocalizedStringResource, image: String, value: T, @ViewBuilder content: () -> Content)
        where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), imagem: image))
    }
    nonisolated public init<T>(_ titleKey: LocalizedStringKey, image: String, value: T, role: TabRole?,
                               @ViewBuilder content: () -> Content) where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), imagem: image))
    }
    @_disfavoredOverload
    nonisolated public init<T>(_ titleResource: LocalizedStringResource, image: String, value: T, role: TabRole?,
                               @ViewBuilder content: () -> Content) where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), imagem: image))
    }
    // título em String, símbolo
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, systemImage: String, value: Value, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(title), sistema: systemImage))
    }
    @_disfavoredOverload
    nonisolated public init<S>(_ title: S, systemImage: String, value: Value, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(title), sistema: systemImage))
    }
    @_disfavoredOverload
    nonisolated public init<S, T>(_ title: S, systemImage: String, value: T, @ViewBuilder content: () -> Content)
        where Value == T?, Label == DefaultTabLabel, S: StringProtocol, T: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(title), sistema: systemImage))
    }
    @_disfavoredOverload
    nonisolated public init<S, T>(_ title: S, systemImage: String, value: T, role: TabRole?, @ViewBuilder content: () -> Content)
        where Value == T?, Label == DefaultTabLabel, S: StringProtocol, T: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(title), sistema: systemImage))
    }
    // chave localizada e recurso, símbolo
    nonisolated public init(_ titleKey: LocalizedStringKey, systemImage: String, value: Value, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), sistema: systemImage))
    }
    @_disfavoredOverload
    nonisolated public init(_ titleResource: LocalizedStringResource, systemImage: String, value: Value,
                            @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), sistema: systemImage))
    }
    nonisolated public init(_ titleKey: LocalizedStringKey, systemImage: String, value: Value, role: TabRole?,
                            @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), sistema: systemImage))
    }
    @_disfavoredOverload
    nonisolated public init(_ titleResource: LocalizedStringResource, systemImage: String, value: Value, role: TabRole?,
                            @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), sistema: systemImage))
    }
    nonisolated public init<T>(_ titleKey: LocalizedStringKey, systemImage: String, value: T, @ViewBuilder content: () -> Content)
        where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), sistema: systemImage))
    }
    @_disfavoredOverload
    nonisolated public init<T>(_ titleResource: LocalizedStringResource, systemImage: String, value: T,
                               @ViewBuilder content: () -> Content) where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), sistema: systemImage))
    }
    nonisolated public init<T>(_ titleKey: LocalizedStringKey, systemImage: String, value: T, role: TabRole?,
                               @ViewBuilder content: () -> Content) where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), sistema: systemImage))
    }
    @_disfavoredOverload
    nonisolated public init<T>(_ titleResource: LocalizedStringResource, systemImage: String, value: T, role: TabRole?,
                               @ViewBuilder content: () -> Content) where Value == T?, Label == DefaultTabLabel, T: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), sistema: systemImage))
    }
    // valor com rótulo vazio, padrão ou do app
    nonisolated public init(value: Value, @ViewBuilder content: () -> Content) where Label == EmptyView {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: EmptyView())
    }
    nonisolated public init<V>(value: V, @ViewBuilder content: () -> Content) where Value == V?, Label == EmptyView, V: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: EmptyView())
    }
    nonisolated public init(value: Value, role: TabRole?, @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotuloDoPapel(role))
    }
    nonisolated public init<V>(value: V, role: TabRole?, @ViewBuilder content: () -> Content)
        where Value == V?, Label == DefaultTabLabel, V: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: _mosRotuloDoPapel(role))
    }
    nonisolated public init(value: Value, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: label())
    }
    nonisolated public init(value: Value, role: TabRole?, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: label())
    }
    nonisolated public init<V>(value: V, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label)
        where Value == V?, V: Hashable {
        self.init(_mosValor: value, papel: nil, conteudo: content(), rotulo: label())
    }
    nonisolated public init<V>(value: V, role: TabRole?, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label)
        where Value == V?, V: Hashable {
        self.init(_mosValor: value, papel: role, conteudo: content(), rotulo: label())
    }
}

/// O rótulo padrão de uma aba só com papel: a lupa e "Buscar" na de busca, vazio nas outras.
@available(macOS 15.0, *)
func _mosRotuloDoPapel(_ papel: TabRole?) -> DefaultTabLabel {
    papel == .search ? _mosRotulo(Text("Buscar"), sistema: "magnifyingglass") : DefaultTabLabel(titulo: nil, imagem: nil)
}

@available(macOS 15.0, *)
extension Tab where Value == Never, Content: View, Label: View {
    @_disfavoredOverload
    public init<S>(_ title: S, image: String, @ViewBuilder content: () -> Content) where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(title), imagem: image))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, image: String, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(title), imagem: image))
    }
    public init(_ titleKey: LocalizedStringKey, image: String, @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), imagem: image))
    }
    @_disfavoredOverload
    public init(_ titleResource: LocalizedStringResource, image: String, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), imagem: image))
    }
    public init(_ titleKey: LocalizedStringKey, image: String, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), imagem: image))
    }
    @_disfavoredOverload
    public init(_ titleResource: LocalizedStringResource, image: String, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), imagem: image))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, systemImage: String, @ViewBuilder content: () -> Content) where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(title), sistema: systemImage))
    }
    @_disfavoredOverload
    public init<S>(_ title: S, systemImage: String, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel, S: StringProtocol {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(title), sistema: systemImage))
    }
    public init(_ titleKey: LocalizedStringKey, systemImage: String, @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), sistema: systemImage))
    }
    @_disfavoredOverload
    public init(_ titleResource: LocalizedStringResource, systemImage: String, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), sistema: systemImage))
    }
    public init(_ titleKey: LocalizedStringKey, systemImage: String, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: _mosRotulo(Text(titleKey), sistema: systemImage))
    }
    @_disfavoredOverload
    public init(_ titleResource: LocalizedStringResource, systemImage: String, role: TabRole?, @ViewBuilder content: () -> Content)
        where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: _mosRotulo(_mosTexto(titleResource), sistema: systemImage))
    }
    public init(@ViewBuilder content: () -> Content) where Label == EmptyView {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: EmptyView())
    }
    public init(role: TabRole?, @ViewBuilder content: () -> Content) where Label == DefaultTabLabel {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: _mosRotuloDoPapel(role))
    }
    public init(@ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.init(_mosValor: nil, papel: nil, conteudo: content(), rotulo: label())
    }
    public init(role: TabRole?, @ViewBuilder content: () -> Content, @ViewBuilder label: () -> Label) {
        self.init(_mosValor: nil, papel: role, conteudo: content(), rotulo: label())
    }
}

// MARK: - TabSection

/// Um grupo de abas. Na barra simples do mOS as abas da seção entram em fila com as outras; o cabeçalho e o rodapé
/// são guardados (aparecem na barra lateral da Apple, que o mOS não tem).
@available(macOS 15.0, *)
public struct TabSection<Header, Content, Footer, SelectionValue> {
    let cabecalho: Header
    let conteudo: Content
    let rodape: Footer
    init(_mosCabecalho cabecalho: Header, conteudo: Content, rodape: Footer) {
        self.cabecalho = cabecalho
        self.conteudo = conteudo
        self.rodape = rodape
    }
}

@available(macOS 15.0, *)
extension TabSection: TabContent where Header: View, Content: TabContent, Footer: View, SelectionValue == Content.TabValue {
    public typealias TabValue = Content.TabValue
    @MainActor @preconcurrency public var _identifiedView: some View { conteudo._identifiedView }
    @MainActor @preconcurrency public var body: TabSection<Header, Content, Footer, SelectionValue> { return self }
}

@available(macOS 15.0, *)
extension TabSection where Content: TabContent, SelectionValue: Hashable {
    public init(@TabContentBuilder<SelectionValue> content: () -> Content, @ViewBuilder header: () -> Header)
        where Header: View, Footer == EmptyView {
        self.init(_mosCabecalho: header(), conteudo: content(), rodape: EmptyView())
    }
    public init(@TabContentBuilder<SelectionValue> content: () -> Content) where Header == EmptyView, Footer == EmptyView {
        self.init(_mosCabecalho: EmptyView(), conteudo: content(), rodape: EmptyView())
    }
    @_disfavoredOverload
    public init<S>(_ title: S, @TabContentBuilder<SelectionValue> content: () -> Content)
        where Header == Text, Footer == EmptyView, S: StringProtocol {
        self.init(_mosCabecalho: Text(title), conteudo: content(), rodape: EmptyView())
    }
    public init(_ titleKey: LocalizedStringKey, @TabContentBuilder<SelectionValue> content: () -> Content)
        where Header == Text, Footer == EmptyView {
        self.init(_mosCabecalho: Text(titleKey), conteudo: content(), rodape: EmptyView())
    }
    @_disfavoredOverload @_alwaysEmitIntoClient
    public init(_ titleResource: LocalizedStringResource, @TabContentBuilder<SelectionValue> content: () -> Content)
        where Header == Text, Footer == EmptyView {
        self.init(content: content, header: { Text(verbatim: String(localized: titleResource)) })
    }
    @_disfavoredOverload
    public init<V>(@TabContentBuilder<V?> content: () -> Content, @ViewBuilder header: () -> Header)
        where Header: View, Footer == EmptyView, SelectionValue == V?, V: Hashable {
        self.init(_mosCabecalho: header(), conteudo: content(), rodape: EmptyView())
    }
    @_disfavoredOverload
    public init<V>(@TabContentBuilder<V?> content: () -> Content) where Header == EmptyView, Footer == EmptyView, SelectionValue == V?, V: Hashable {
        self.init(_mosCabecalho: EmptyView(), conteudo: content(), rodape: EmptyView())
    }
    @_disfavoredOverload
    public init<V, S>(_ title: S, @TabContentBuilder<V?> content: () -> Content)
        where Header == Text, Footer == EmptyView, SelectionValue == V?, V: Hashable, S: StringProtocol {
        self.init(_mosCabecalho: Text(title), conteudo: content(), rodape: EmptyView())
    }
    @_disfavoredOverload
    public init<V>(_ titleKey: LocalizedStringKey, @TabContentBuilder<V?> content: () -> Content)
        where Header == Text, Footer == EmptyView, SelectionValue == V?, V: Hashable {
        self.init(_mosCabecalho: Text(titleKey), conteudo: content(), rodape: EmptyView())
    }
    @_disfavoredOverload @_alwaysEmitIntoClient
    public init<V>(_ titleResource: LocalizedStringResource, @TabContentBuilder<V?> content: () -> Content)
        where Header == Text, Footer == EmptyView, SelectionValue == V?, V: Hashable {
        self.init(content: content, header: { Text(verbatim: String(localized: titleResource)) })
    }
    @usableFromInline @_disfavoredOverload
    init<V>(@TabContentBuilder<V?> liftedContent content: () -> Content, @ViewBuilder header: () -> Header)
        where Header: View, Footer == EmptyView, SelectionValue == V?, V: Hashable {
        self.init(_mosCabecalho: header(), conteudo: content(), rodape: EmptyView())
    }
    @usableFromInline @_disfavoredOverload
    init<V>(@TabContentBuilder<V?> liftedContent content: () -> Content) where Header == EmptyView, Footer == EmptyView, SelectionValue == V?, V: Hashable {
        self.init(_mosCabecalho: EmptyView(), conteudo: content(), rodape: EmptyView())
    }
    @usableFromInline @_disfavoredOverload
    init<V, S>(_ title: S, @TabContentBuilder<V?> liftedContent content: () -> Content)
        where Header == Text, Footer == EmptyView, SelectionValue == V?, V: Hashable, S: StringProtocol {
        self.init(_mosCabecalho: Text(title), conteudo: content(), rodape: EmptyView())
    }
    @usableFromInline @_disfavoredOverload
    init<V>(_ titleKey: LocalizedStringKey, @TabContentBuilder<V?> liftedContent content: () -> Content)
        where Header == Text, Footer == EmptyView, SelectionValue == V?, V: Hashable {
        self.init(_mosCabecalho: Text(titleKey), conteudo: content(), rodape: EmptyView())
    }
}

// MARK: - TabView com TabContent

@available(macOS 15.0, *)
func _mosMontarAbas<V: Hashable, C: TabContent>(_ content: () -> C) -> (TabContentBuilder<V>.Content<C>, [AnyView], [AnyHashable?]) {
    let build = MOSTabBuild()
    MOSTabBuild.stack.append(build)
    _MOSTabValores.pilha.append([])
    // o construtor de várias abas já chama _identifiedView; o de uma aba só deixa para o Content
    let c = content()
    let corpo = TabContentBuilder<V>.Content(c)
    let valores = _MOSTabValores.pilha.removeLast()
    MOSTabBuild.stack.removeLast()
    return (corpo, build.labels, valores)
}

@available(macOS 15.0, *)
extension TabView {
    nonisolated public init<C>(selection: Binding<SelectionValue>, @TabContentBuilder<SelectionValue> content: () -> C)
        where Content == TabContentBuilder<SelectionValue>.Content<C>, C: TabContent {
        let (corpo, rotulos, valores) = MainActor.assumeIsolated { () -> (Content, [AnyView], [AnyHashable?]) in _mosMontarAbas(content) }
        self.init(_mosContent: corpo, labels: rotulos, selection: selection, valores: valores)
    }
    nonisolated public init<C>(@TabContentBuilder<Never> content: () -> C)
        where SelectionValue == Never, Content == TabContentBuilder<Never>.Content<C>, C: TabContent {
        let (corpo, rotulos, _) = MainActor.assumeIsolated { () -> (Content, [AnyView], [AnyHashable?]) in _mosMontarAbas(content) }
        self.init(_mosContent: corpo, labels: rotulos, selection: nil, valores: [])
    }
    /// A visibilidade da barra lateral das abas não existe no mOS (barra simples): o binding é guardado e não muda.
    @available(macOS 15.0, *)
    nonisolated public init<C>(selection: Binding<SelectionValue>, sidebarVisibility: Binding<Visibility>,
                               @TabContentBuilder<SelectionValue> content: () -> C)
        where Content == TabContentBuilder<SelectionValue>.Content<C>, C: TabContent {
        self.init(selection: selection, content: content)
    }
    @available(macOS 15.0, *)
    nonisolated public init<C>(sidebarVisibility: Binding<Visibility>, @TabContentBuilder<Never> content: () -> C)
        where SelectionValue == Never, Content == TabContentBuilder<Never>.Content<C>, C: TabContent {
        self.init(content: content)
    }
}
