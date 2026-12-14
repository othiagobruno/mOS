// mOS — a parte do SwiftUICore que o Core Data do SwiftUI usa: o `EnvironmentValues.managedObjectContext` e o
// contexto padrão do ambiente. Fica neste módulo porque o EnvironmentValues é dele: o nome mangled sai sem contexto
// de extensão ($s7SwiftUI17EnvironmentValuesV20managedObjectContext...), como no SDK. Os property wrappers estão em
// UI/MOSFrenteCompat.swift. Dentro de `#if canImport(CoreData)`: no build completo o SwiftUI pode compilar antes do
// CoreData.
#if canImport(CoreData)
public import Foundation
public import CoreData
public import AppKit
import MOSBridge

/// O contexto padrão do ambiente. No macOS é um contexto sem coordenador, em que a busca falha; aqui é um contexto de
/// fila principal sem coordenador, em que a busca devolve vazio.
package enum _MOSContextoCoreData {
    // NSMainQueueConcurrencyType = 2 (o `.mainQueue` Swift é do overlay Swift do CoreData, que este módulo não lê)
    nonisolated(unsafe) package static let padrao =
        NSManagedObjectContext(__concurrencyType: NSManagedObjectContextConcurrencyType(rawValue: 2)!)
}

private struct _MOSManagedObjectContextKey: EnvironmentKey {
    static var defaultValue: NSManagedObjectContext { _MOSContextoCoreData.padrao }
}

@available(OpenSwiftUI_v1_0, *)
extension EnvironmentValues {
    /// O contexto do Core Data que os FetchRequest desta hierarquia usam.
    public var managedObjectContext: NSManagedObjectContext {
        get { self[_MOSManagedObjectContextKey.self] }
        set { self[_MOSManagedObjectContextKey.self] = newValue }
    }
}
#endif

// MARK: - GraphicsContext: formas públicas do SDK que faltavam
//
// Sobre o gravador do Canvas do mOS (Core/MOSGraphicsContext.swift). Os filtros novos são guardados como os outros
// (o mOS não aplica filtro de camada). Os shadings viram os casos que o armazenamento do OpenSwiftUI já tem:
// shader e backdrop pelos próprios casos, malha de gradiente como estilo. A medida do texto usa o mesmo motor de
// texto que desenha o Canvas (MOSTextLayout), com a fonte padrão do corpo (13 pt) e o texto resolvido sem ambiente.

public import CoreGraphics

@available(macOS 12.0, *)
extension GraphicsContext.Filter {
    public static func alphaMultiply(_ color: Color) -> GraphicsContext.Filter { .init(kind: "alphaMultiply") }
    public static func colorMatrix(_ matrix: ColorMatrix, isPremultiplied: Bool) -> GraphicsContext.Filter {
        .init(kind: "colorMatrix")
    }
    public static func colorShader(_ shader: Shader) -> GraphicsContext.Filter { .init(kind: "colorShader") }
    public static func distortionShader(_ shader: Shader, maxSampleOffset: CGSize) -> GraphicsContext.Filter {
        .init(kind: "distortionShader")
    }
    public static func layerShader(_ shader: Shader, maxSampleOffset: CGSize) -> GraphicsContext.Filter {
        .init(kind: "layerShader")
    }
}

@available(macOS 12.0, *)
extension GraphicsContext.Shading {
    /// O fundo atrás da camada. O mOS não lê o que já foi desenhado: sai transparente.
    public static var backdrop: GraphicsContext.Shading {
        .init(storage: .backdrop(Color.Resolved(colorSpace: .sRGB, red: 0, green: 0, blue: 0, opacity: 0)))
    }
    public static func shader(_ shader: Shader, bounds: CGRect = .zero) -> GraphicsContext.Shading {
        .init(storage: .shader(shader, bounds))
    }
    public static func meshGradient(_ mesh: MeshGradient) -> GraphicsContext.Shading {
        .init(storage: .style(AnyShapeStyle(mesh)))
    }
    public static func radialGradient(_ gradient: Gradient, startCenter: CGPoint, startRadius: CGFloat,
                                      endCenter: CGPoint, endRadius: CGFloat,
                                      options: GraphicsContext.GradientOptions = GraphicsContext.GradientOptions())
        -> GraphicsContext.Shading {
        .init(storage: .gradient(.gradient(gradient),
                                 geometry: .radial2(startCenter, startRadius, endCenter, endRadius), options: options))
    }
}

@available(macOS 12.0, *)
extension GraphicsContext.ResolvedText {
    private var _mosTexto: String { text._resolveText(in: EnvironmentValues()) }
    private static let _mosCorpo: CGFloat = 13

    /// O tamanho do texto quebrado dentro de `size`, como o Canvas o desenha.
    public func measure(in size: CGSize) -> CGSize {
        MOSTextLayout.boundingRect(_mosTexto, maxSize: size, size: Self._mosCorpo).size
    }
    /// A linha de base da primeira linha, medida do topo.
    public func firstBaseline(in size: CGSize) -> CGFloat {
        let linha = MOSTextLayout.boundingRect("Ag", maxSize: size, size: Self._mosCorpo).height
        return (linha * 0.8).rounded()
    }
    /// A linha de base da última linha, medida do topo.
    public func lastBaseline(in size: CGSize) -> CGFloat {
        let linha = MOSTextLayout.boundingRect("Ag", maxSize: size, size: Self._mosCorpo).height
        return measure(in: size).height - (linha * 0.2).rounded()
    }
}

// MARK: - AttributedTextFormatting
//
// A definição de formatação de um TextEditor de AttributedString (macOS 26): restrições de valor por atributo
// (ValueConstraint) compostas pelo DefinitionBuilder. O `constrain(_:)` aplica de verdade as restrições a um
// AttributedString ou a um AttributeContainer: cada atributo restrito que tem um valor fora do conjunto permitido
// volta ao valor padrão. As definições primitivas (vazia, tupla, any, condicional, opcional e a restrição) se aplicam
// pelo protocolo interno `_MOSRestringe`; as do app caem no `body` até chegar numa primitiva. O modificador de View
// guarda a definição e não muda o editor de texto do mOS, que ainda não aplica atributos durante a edição.

@available(macOS 26.0, *)
public enum AttributedTextFormatting {}

@available(macOS 26.0, *)
extension AttributedTextFormatting {
    public struct _Inputs<Definition> { init() {} }
    public struct _Outputs<Definition> { init() {} }
}

@available(macOS 26.0, *)
public protocol AttributedTextFormattingDefinition<Scope> {
    associatedtype Body: AttributedTextFormattingDefinition
    associatedtype Scope: AttributeScope where Self.Scope == Self.Body.Scope
    @AttributedTextFormatting.DefinitionBuilder<Self.Scope> var body: Self.Body { get }
    static func _makeDefinition(_ inputs: AttributedTextFormatting._Inputs<Self>) -> AttributedTextFormatting._Outputs<Self>
}

/// A aplicação de uma definição primitiva a um contêiner de atributos.
@available(macOS 26.0, *)
protocol _MOSRestringe { func _mosRestringir(_ c: inout AttributeContainer) }

@available(macOS 26.0, *)
extension AttributedTextFormattingDefinition {
    public static func _makeDefinition(_ inputs: AttributedTextFormatting._Inputs<Self>) -> AttributedTextFormatting._Outputs<Self> {
        AttributedTextFormatting._Outputs()
    }

    func _mosAplicar(_ c: inout AttributeContainer) {
        if let p = self as? any _MOSRestringe { p._mosRestringir(&c); return }
        if Body.self == Self.self { return }
        body._mosAplicar(&c)
    }

    public func constrain(_ string: inout AttributedString) {
        for run in string.runs {
            var c = run.attributes
            _mosAplicar(&c)
            if c != run.attributes { string[run.range].setAttributes(c) }
        }
    }

    public func constrain(_ container: inout AttributeContainer) { _mosAplicar(&container) }

    public typealias ValueConstraint = AttributedTextFormatting.ValueConstraint
}

@available(macOS 26.0, *)
extension AttributedTextFormatting {
    @resultBuilder public struct DefinitionBuilder<Scope> {
        public static func buildExpression<D>(_ definition: D) -> D where Scope == D.Scope, D: AttributedTextFormattingDefinition {
            definition
        }
        public static func buildBlock<D>(_ definition: D) -> D where D: AttributedTextFormattingDefinition { definition }
        public static func buildBlock<S>() -> AttributedTextFormatting.EmptyDefinition<S> where S: AttributeScope { .init() }
        public static func buildBlock<F, each D>(_ first: F, _ definition: repeat each D)
            -> AttributedTextFormatting.TupleDefinition<F.Scope, F, repeat each D>
            where F: AttributedTextFormattingDefinition, repeat each D: AttributedTextFormattingDefinition {
            .init(definition: first, repeat each definition)
        }
        public static func buildLimitedAvailability<D>(_ definition: D) -> AttributedTextFormatting.AnyDefinition<Scope>
            where Scope == D.Scope, D: AttributedTextFormattingDefinition {
            .init(definition)
        }
        public static func buildIf<D>(_ definition: D?) -> D? where Scope == D.Scope, D: AttributedTextFormattingDefinition {
            definition
        }
        public static func buildEither<T, F>(first: T) -> _ConditionalContent<T, F>
            where Scope == T.Scope, T: AttributedTextFormattingDefinition, F: AttributedTextFormattingDefinition, T.Scope == F.Scope {
            _ConditionalContent(storage: .trueContent(first))
        }
        public static func buildEither<T, F>(second: F) -> _ConditionalContent<T, F>
            where Scope == T.Scope, T: AttributedTextFormattingDefinition, F: AttributedTextFormattingDefinition, T.Scope == F.Scope {
            _ConditionalContent(storage: .falseContent(second))
        }
    }

    public struct EmptyDefinition<Scope>: AttributedTextFormattingDefinition, _MOSRestringe where Scope: AttributeScope {
        public init() {}
        public var body: AttributedTextFormatting.EmptyDefinition<Scope> { self }
        public static func _makeDefinition(_ inputs: AttributedTextFormatting._Inputs<AttributedTextFormatting.EmptyDefinition<Scope>>) -> AttributedTextFormatting._Outputs<AttributedTextFormatting.EmptyDefinition<Scope>> {
            AttributedTextFormatting._Outputs()
        }
        func _mosRestringir(_ c: inout AttributeContainer) {}
    }

    public struct AnyDefinition<Scope>: AttributedTextFormattingDefinition, _MOSRestringe where Scope: AttributeScope {
        let _aplicar: (inout AttributeContainer) -> Void
        public init<D>(_ definition: D) where Scope == D.Scope, D: AttributedTextFormattingDefinition {
            _aplicar = { definition._mosAplicar(&$0) }
        }
        public var body: AttributedTextFormatting.AnyDefinition<Scope> { self }
        public static func _makeDefinition(_ inputs: AttributedTextFormatting._Inputs<AttributedTextFormatting.AnyDefinition<Scope>>) -> AttributedTextFormatting._Outputs<AttributedTextFormatting.AnyDefinition<Scope>> {
            AttributedTextFormatting._Outputs()
        }
        func _mosRestringir(_ c: inout AttributeContainer) { _aplicar(&c) }
    }

    public struct TupleDefinition<Scope, each Definition>: AttributedTextFormattingDefinition, _MOSRestringe
        where Scope: AttributeScope, repeat each Definition: AttributedTextFormattingDefinition {
        let _definicoes: (repeat each Definition)
        public init(definition: repeat each Definition) { _definicoes = (repeat each definition) }
        public var body: AttributedTextFormatting.TupleDefinition<Scope, repeat each Definition> { self }
        public static func _makeDefinition(_ inputs: AttributedTextFormatting._Inputs<AttributedTextFormatting.TupleDefinition<Scope, repeat each Definition>>) -> AttributedTextFormatting._Outputs<AttributedTextFormatting.TupleDefinition<Scope, repeat each Definition>> {
            AttributedTextFormatting._Outputs()
        }
        func _mosRestringir(_ c: inout AttributeContainer) {
            for d in repeat each _definicoes { d._mosAplicar(&c) }
        }
    }
}

@available(macOS 26.0, *)
extension Optional: AttributedTextFormattingDefinition where Wrapped: AttributedTextFormattingDefinition {
    public var body: some AttributedTextFormattingDefinition<Wrapped.Scope> { AttributedTextFormatting.AnyDefinition<Wrapped.Scope>(self) }
    public typealias Scope = Wrapped.Scope
}

@available(macOS 26.0, *)
extension Optional: _MOSRestringe where Wrapped: AttributedTextFormattingDefinition {
    func _mosRestringir(_ c: inout AttributeContainer) { self?._mosAplicar(&c) }
}

@available(macOS 26.0, *)
extension _ConditionalContent: AttributedTextFormattingDefinition
    where TrueContent: AttributedTextFormattingDefinition, FalseContent: AttributedTextFormattingDefinition,
          TrueContent.Scope == FalseContent.Scope {
    public typealias Scope = TrueContent.Scope
    public var body: _ConditionalContent<TrueContent, FalseContent> { self }
    public static func _makeDefinition(_ inputs: AttributedTextFormatting._Inputs<_ConditionalContent<TrueContent, FalseContent>>)
        -> AttributedTextFormatting._Outputs<_ConditionalContent<TrueContent, FalseContent>> {
        AttributedTextFormatting._Outputs()
    }
}

@available(macOS 26.0, *)
extension _ConditionalContent: _MOSRestringe
    where TrueContent: AttributedTextFormattingDefinition, FalseContent: AttributedTextFormattingDefinition,
          TrueContent.Scope == FalseContent.Scope {
    func _mosRestringir(_ c: inout AttributeContainer) {
        switch storage {
        case let .trueContent(t): t._mosAplicar(&c)
        case let .falseContent(f): f._mosAplicar(&c)
        }
    }
}

@available(macOS 26.0, *)
public protocol AttributedTextValueConstraint: Hashable, Sendable, AttributedTextFormattingDefinition {
    associatedtype AttributeKey: AttributedStringKey where Self.AttributeKey.Value: Sendable
    func constrain(_ container: inout Self.Attributes)
}

@available(macOS 26.0, *)
extension AttributedTextValueConstraint {
    public typealias Attributes = AttributedTextFormatting.AttributeContainerProxy<Self.Scope, Self.AttributeKey>
}

@available(macOS 26.0, *)
extension AttributedTextValueConstraint {
    public var body: Self { self }
}

@available(macOS 26.0, *)
extension AttributedTextValueConstraint {
    public static func _makeDefinition(_ inputs: AttributedTextFormatting._Inputs<Self>) -> AttributedTextFormatting._Outputs<Self> {
        AttributedTextFormatting._Outputs()
    }
    func _mosRestringirValor(_ c: inout AttributeContainer) {
        var p = Attributes(_c: c)
        constrain(&p)
        c = p._c
    }
}

@available(macOS 26.0, *)
extension AttributedTextFormatting {
    public struct ValueConstraint<Scope, AttributeKey>: AttributedTextValueConstraint, _MOSRestringe
        where Scope: AttributeScope, AttributeKey: AttributedStringKey, AttributeKey.Value: Sendable {
        let _permitidos: Set<AttributeKey.Value?>
        let _padrao: AttributeKey.Value?

        public init(for keyPath: KeyPath<Scope, AttributeKey>, values allowedValues: Set<AttributeKey.Value?>,
                    default defaultValue: AttributeKey.Value?) {
            _permitidos = allowedValues; _padrao = defaultValue
        }
        public init(for attribute: AttributeKey.Type, values allowedValues: Set<AttributeKey.Value?>,
                    default defaultValue: AttributeKey.Value?) {
            _permitidos = allowedValues; _padrao = defaultValue
        }

        /// Um valor fora dos permitidos volta ao padrão.
        public func constrain(_ container: inout AttributedTextFormatting.ValueConstraint<Scope, AttributeKey>.Attributes) {
            if !_permitidos.contains(container[AttributeKey.self]) { container[AttributeKey.self] = _padrao }
        }

        public typealias Body = AttributedTextFormatting.ValueConstraint<Scope, AttributeKey>

        public static func == (a: Self, b: Self) -> Bool { a._permitidos == b._permitidos && a._padrao == b._padrao }
        public func hash(into hasher: inout Hasher) { hasher.combine(_permitidos); hasher.combine(_padrao) }

        func _mosRestringir(_ c: inout AttributeContainer) { _mosRestringirValor(&c) }
    }
}

@available(macOS 26.0, *)
extension AttributedTextFormatting {
    /// Os atributos de um trecho, como a restrição os vê: só o atributo dela pode ser escrito.
    @dynamicMemberLookup
    public struct AttributeContainerProxy<Scope, Attribute>: @unchecked Sendable
        where Scope: AttributeScope, Attribute: AttributedStringKey, Attribute.Value: Sendable {
        var _c: AttributeContainer
        init(_c: AttributeContainer) { self._c = _c }

        public subscript<K>(key: K.Type) -> K.Value? where K: AttributedStringKey, K.Value: Sendable {
            mutating get { _c[K.self] }
        }
        public subscript<K>(dynamicMember keyPath: KeyPath<AttributeDynamicLookup, K>) -> K.Value?
            where K: AttributedStringKey, K.Value: Sendable {
            mutating get { _c[K.self] }
        }
        public subscript<K>(dynamicMember keyPath: KeyPath<Scope, K>) -> K.Value?
            where K: AttributedStringKey, K.Value: Sendable {
            mutating get { _c[K.self] }
        }
        public subscript(key: Attribute.Type) -> Attribute.Value? {
            get { _c[Attribute.self] }
            set { _c[Attribute.self] = newValue }
        }
        public subscript(dynamicMember keyPath: KeyPath<Scope, Attribute>) -> Attribute.Value? {
            get { _c[Attribute.self] }
            set { _c[Attribute.self] = newValue }
        }
        public subscript(dynamicMember keyPath: KeyPath<AttributeDynamicLookup, Attribute>) -> Attribute.Value? {
            get { _c[Attribute.self] }
            set { _c[Attribute.self] = newValue }
        }
        public subscript<S>(dynamicMember keyPath: KeyPath<Scope, S>) -> AttributeContainerProxy<Scope, Attribute>.Scoped<S>
            where S: AttributeScope {
            get { Scoped(_c: _c) }
            set { _c = newValue._c }
        }
        @_disfavoredOverload
        public subscript<S>(dynamicMember keyPath: KeyPath<AttributeScopes, S.Type>) -> AttributeContainerProxy<Scope, Attribute>.Scoped<S>
            where S: AttributeScope {
            get { Scoped(_c: _c) }
            set { _c = newValue._c }
        }
        public subscript<S>(scope: S.Type) -> AttributeContainerProxy<Scope, Attribute>.Scoped<S> where S: AttributeScope {
            get { Scoped(_c: _c) }
            set { _c = newValue._c }
        }
    }
}

@available(macOS 26.0, *)
extension AttributedTextFormatting.AttributeContainerProxy {
    @dynamicMemberLookup
    public struct Scoped<Subscope>: @unchecked Sendable where Subscope: AttributeScope {
        var _c: AttributeContainer
        init(_c: AttributeContainer) { self._c = _c }
        public subscript<K>(dynamicMember keyPath: KeyPath<Subscope, K>) -> K.Value?
            where K: AttributedStringKey, K.Value: Sendable {
            mutating get { _c[K.self] }
        }
        public subscript(dynamicMember keyPath: KeyPath<Subscope, Attribute>) -> Attribute.Value? {
            get { _c[Attribute.self] }
            set { _c[Attribute.self] = newValue }
        }
    }
}

@available(macOS 26.0, *)
extension View {
    nonisolated public func attributedTextFormattingDefinition<D>(_ definition: D) -> some View
        where D: AttributedTextFormattingDefinition { self }
    nonisolated public func attributedTextFormattingDefinition<S>(_ scope: S.Type) -> some View where S: AttributeScope { self }
    nonisolated public func attributedTextFormattingDefinition<S>(_ path: KeyPath<AttributeScopes, S.Type>) -> some View
        where S: AttributeScope { self }
}

// MARK: - Rolagem do macOS 10.15: as peças do SwiftUICore
//
// O `_ScrollLayout` (o retrato da rolagem que o `_ScrollableLayout` recebe por item), o modo de animação da rolagem e
// o `Transaction._scrollViewAnimates`. O resto da família (`_ScrollView`, `_ScrollViewConfig`, `_ScrollableLayout`,
// `_PagingView`...) está em UI/MOSFrenteCompat.swift. Ficam neste módulo para o nome mangled sair sem contexto de
// extensão, como no SDK.

@available(macOS 10.15, *)
public struct _ScrollLayout: Equatable {
    public var contentOffset: CGPoint
    public var size: CGSize
    public var visibleRect: CGRect

    public init(contentOffset: CGPoint, size: CGSize, visibleRect: CGRect) {
        self.contentOffset = contentOffset
        self.size = size
        self.visibleRect = visibleRect
    }

    public static func == (a: _ScrollLayout, b: _ScrollLayout) -> Bool {
        a.contentOffset == b.contentOffset && a.size == b.size && a.visibleRect == b.visibleRect
    }
}

/// Quando uma troca de deslocamento da rolagem anima.
@available(macOS 10.15, *)
public enum _ScrollViewAnimationMode: Hashable {
    case never
    case discreteChanges
    case always
}

private struct _MOSChaveAnimacaoRolagem: TransactionKey {
    static var defaultValue: _ScrollViewAnimationMode { .discreteChanges }
}

@available(macOS 10.15, *)
extension Transaction {
    /// Se a rolagem anima a troca de deslocamento nesta transação (padrão: só nas trocas discretas).
    public var _scrollViewAnimates: _ScrollViewAnimationMode {
        get { self[_MOSChaveAnimacaoRolagem.self] }
        set { self[_MOSChaveAnimacaoRolagem.self] = newValue }
    }
}

// MARK: ImageRenderer(_content:)

/// O inicializador com rótulo `_content` que os apps do sistema chamam (`$s7SwiftUI13ImageRendererC8_contentACyxGx_tcfC`).
/// Fica aqui, no módulo da classe, para o nome mangled sair sem contexto de extensão, como no SDK. Faz o mesmo que o
/// `init(content:)`. As propriedades com sublinhado (`_scale`, `_isOpaque`...) estão em UI/MOSFrenteCompat.swift, porque
/// no SDK elas vêm de uma extensão do módulo SwiftUI.
extension ImageRenderer {
    public convenience init(_content view: Content) {
        self.init(content: view)
    }
}

// MARK: LazyLayout_V1

/// O protocolo de layout preguiçoso do SwiftUI (SPI, fora do .tbd do SDK; os apps do sistema o usam por
/// `_VariadicView.Tree(_LazyLayoutRoot_V1(layout)) { ... }`). O layout mede (`sizeThatFits`) e põe as subviews
/// (`place`), que se posicionam por `place_v2(at:anchor:proposal:)`. No mOS, o `_LazyLayoutRoot_V1` (em
/// UI/MOSFrenteCompat.swift) liga o protocolo a um `Layout` comum. Todas as subviews são montadas, e as que o `place` não
/// posiciona ficam fora da área visível. O layout sai certo, mas a montagem não é preguiçosa. As posições são locais à
/// área do layout. Os tipos ficam neste módulo porque no SDK o `sizeThatFits` da subview é de uma extensão do módulo
/// SwiftUI sobre um tipo do SwiftUICore (`$s7SwiftUI22_LazyLayout_Subview_V1VAAE12sizeThatFits...`).
public protocol LazyLayout_V1: Animatable {
    associatedtype Cache
    static var initialCache: Cache { get }
    static var layoutProperties: _LazyLayout_Properties_V1 { get }
    func sizeThatFits(proposedSize: ProposedViewSize, subviews: _LazyLayout_Subviews_V1,
                      context: _LazyLayout_SizeAndSpacingContext_V1, cache: Cache) -> CGSize
    func spacing(subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_SizeAndSpacingContext_V1, cache: Cache) -> ViewSpacing
    func place(subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_PlacementContext_V1, cache: inout Cache,
               in placements: inout _LazyLayout_Placements_V1)
    func estimatedPlacement(subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_EstimatedPlacementContext_V1,
                            cache: Cache, in placements: inout _LazyLayout_EstimatedPlacements_V1)
    func proposeSizes(at index: Int, subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_PlacementContext_V1,
                      cache: Cache, in sizes: inout _LazyLayout_ProposedSizes_V1)
    func boundingRect(at index: Int, subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_PlacementContext_V1,
                      cache: Cache) -> CGRect?
    func initialPlacement(newIndex: Int, newPlacedSubviews: [_LazyLayout_PlacedSubview_V1],
                          oldPlacedSubviews: [_LazyLayout_PlacedSubview_V1], wasInsertedToSubviews: Bool,
                          context: _LazyLayout_PlacementContext_V1, subviews: _LazyLayout_Subviews_V1,
                          cache: Cache) -> _LazyLayout_Placement_V1
    func finalPlacement(oldIndex: Int, oldPlacedSubviews: [_LazyLayout_PlacedSubview_V1],
                        newPlacedSubviews: [_LazyLayout_PlacedSubview_V1], wasRemovedFromSubviews: Bool,
                        context: _LazyLayout_PlacementContext_V1, subviews: _LazyLayout_Subviews_V1,
                        cache: Cache) -> _LazyLayout_Placement_V1
}

/// Propriedades do layout preguiçoso. O mOS não lê nenhuma: monta tudo, sem cabeçalhos fixos.
public struct _LazyLayout_Properties_V1 {
    public init() {}
}

public struct _LazyLayout_SizeAndSpacingContext_V1 {
    package init() {}
}

public struct _LazyLayout_PlacementContext_V1 {
    package var _size: CGSize
    package var _visibleRect: CGRect
    package init(size: CGSize, visibleRect: CGRect) { _size = size; _visibleRect = visibleRect }
    /// O tamanho dado ao layout.
    public var size: CGSize { _size }
    /// A parte visível, nas coordenadas do layout (no mOS, a área inteira).
    public var visibleRect: CGRect { _visibleRect }
}

public struct _LazyLayout_EstimatedPlacementContext_V1 {
    package var _visibleRect: CGRect
    package init(visibleRect: CGRect) { _visibleRect = visibleRect }
    public var visibleRect: CGRect { _visibleRect }
}

/// Uma subview posicionada: o índice dela e onde ficou.
public struct _LazyLayout_PlacedSubview_V1 {
    package var _index: Int
    package var _position: CGPoint
    package var _anchor: UnitPoint
    package var _proposal: ProposedViewSize
    package init(index: Int, position: CGPoint, anchor: UnitPoint, proposal: ProposedViewSize) {
        _index = index; _position = position; _anchor = anchor; _proposal = proposal
    }
    public var index: Int { _index }
    public var position: CGPoint { _position }
    public var anchor: UnitPoint { _anchor }
    public var proposal: ProposedViewSize { _proposal }
}

/// Onde uma subview entra (`initialPlacement`) ou de onde sai (`finalPlacement`) numa transição.
public struct _LazyLayout_Placement_V1 {
    public var position: CGPoint
    public var anchor: UnitPoint
    public var proposal: ProposedViewSize
    public init(position: CGPoint, anchor: UnitPoint = .topLeading, proposal: ProposedViewSize = .unspecified) {
        self.position = position; self.anchor = anchor; self.proposal = proposal
    }
    package init(_ placed: _LazyLayout_PlacedSubview_V1) {
        self.init(position: placed._position, anchor: placed._anchor, proposal: placed._proposal)
    }
}

/// O tamanho proposto a uma subview (`_LazyLayout_Subview_V1.proposeSize`).
public struct _LazyLayout_ProposedSubview_V1 {
    package var _index: Int
    package var _proposal: ProposedViewSize
    package init(index: Int, proposal: ProposedViewSize) { _index = index; _proposal = proposal }
    public var index: Int { _index }
    public var proposal: ProposedViewSize { _proposal }
}

public struct _LazyLayout_ProposedSizes_V1 {
    public var subviews: [_LazyLayout_ProposedSubview_V1]
    package init(subviews: [_LazyLayout_ProposedSubview_V1] = []) { self.subviews = subviews }
}

/// O que o `place` devolve: as subviews posicionadas e o retângulo em que elas valem.
public struct _LazyLayout_Placements_V1 {
    public var subviews: [_LazyLayout_PlacedSubview_V1]
    public var validRect: CGRect
    package init(subviews: [_LazyLayout_PlacedSubview_V1] = [], validRect: CGRect) {
        self.subviews = subviews; self.validRect = validRect
    }
}

public struct _LazyLayout_EstimatedPlacements_V1 {
    public var subviews: [_LazyLayout_PlacedSubview_V1]
    package init(subviews: [_LazyLayout_PlacedSubview_V1] = []) { self.subviews = subviews }
}

/// Uma subview do layout preguiçoso, sobre a `LayoutSubview` do `Layout` que a hospeda.
public struct _LazyLayout_Subview_V1 {
    package var _base: LayoutSubview
    package var _index: Int
    package init(base: LayoutSubview, index: Int) { _base = base; _index = index }

    /// O resultado de uma operação sobre a subview: o valor, ou `cancelled` quando a subview já não está no layout.
    public enum SubviewResult<A> {
        case value(A)
        case cancelled
        public var value: A? {
            if case .value(let v) = self { return v }
            return nil
        }
    }

    public var index: Int { _index }

    public func proposeSize(_ proposal: ProposedViewSize) -> _LazyLayout_ProposedSubview_V1 {
        _LazyLayout_ProposedSubview_V1(index: _index, proposal: proposal)
    }

    /// Posiciona a subview: o ponto é local ao layout, e a âncora diz que ponto da subview fica nele.
    public func place_v2(at position: CGPoint, anchor: UnitPoint, proposal: ProposedViewSize)
        -> SubviewResult<_LazyLayout_PlacedSubview_V1> {
        .value(_LazyLayout_PlacedSubview_V1(index: _index, position: position, anchor: anchor, proposal: proposal))
    }
}

/// As subviews do layout preguiçoso, em ordem.
public struct _LazyLayout_Subviews_V1 {
    package var _base: LayoutSubviews
    package init(_ base: LayoutSubviews) { _base = base }

    public var count: Int { _base.count }
    public subscript(index: Int) -> _LazyLayout_Subview_V1 {
        _LazyLayout_Subview_V1(base: _base[_base.startIndex + index], index: index)
    }

    /// As subviews a partir de `index`, até o fim.
    public func views(from index: Int) -> SubviewsSequence { SubviewsSequence(_subviews: self, _start: index) }

    public struct SubviewsSequence: Sequence {
        package var _subviews: _LazyLayout_Subviews_V1
        package var _start: Int
        public func makeIterator() -> SubviewsIterator { SubviewsIterator(_subviews: _subviews, _next: _start) }
    }

    public struct SubviewsIterator: IteratorProtocol {
        package var _subviews: _LazyLayout_Subviews_V1
        package var _next: Int
        public mutating func next() -> _LazyLayout_Subview_V1? {
            guard _next >= 0, _next < _subviews.count else { return nil }
            defer { _next += 1 }
            return _subviews[_next]
        }
    }
}

extension LazyLayout_V1 {
    public static var layoutProperties: _LazyLayout_Properties_V1 { _LazyLayout_Properties_V1() }

    public func spacing(subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_SizeAndSpacingContext_V1,
                        cache: Cache) -> ViewSpacing {
        ViewSpacing()
    }

    public func estimatedPlacement(subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_EstimatedPlacementContext_V1,
                                   cache: Cache, in placements: inout _LazyLayout_EstimatedPlacements_V1) {}

    public func proposeSizes(at index: Int, subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_PlacementContext_V1,
                             cache: Cache, in sizes: inout _LazyLayout_ProposedSizes_V1) {}

    public func boundingRect(at index: Int, subviews: _LazyLayout_Subviews_V1, context: _LazyLayout_PlacementContext_V1,
                             cache: Cache) -> CGRect? { nil }

    /// Sem transição própria: a subview nova entra já no lugar dela.
    public func initialPlacement(newIndex: Int, newPlacedSubviews: [_LazyLayout_PlacedSubview_V1],
                                 oldPlacedSubviews: [_LazyLayout_PlacedSubview_V1], wasInsertedToSubviews: Bool,
                                 context: _LazyLayout_PlacementContext_V1, subviews: _LazyLayout_Subviews_V1,
                                 cache: Cache) -> _LazyLayout_Placement_V1 {
        if let p = newPlacedSubviews.first(where: { $0._index == newIndex }) { return _LazyLayout_Placement_V1(p) }
        return _LazyLayout_Placement_V1(position: .zero)
    }

    /// Sem transição própria: a subview que sai fica onde estava.
    public func finalPlacement(oldIndex: Int, oldPlacedSubviews: [_LazyLayout_PlacedSubview_V1],
                               newPlacedSubviews: [_LazyLayout_PlacedSubview_V1], wasRemovedFromSubviews: Bool,
                               context: _LazyLayout_PlacementContext_V1, subviews: _LazyLayout_Subviews_V1,
                               cache: Cache) -> _LazyLayout_Placement_V1 {
        if let p = oldPlacedSubviews.first(where: { $0._index == oldIndex }) { return _LazyLayout_Placement_V1(p) }
        return _LazyLayout_Placement_V1(position: .zero)
    }
}

// MARK: WithCurrentWindowAction

/// Entrega a janela do app ao bloco (`EnvironmentValues.withCurrentWindow`). No mOS é a janela-chave do app, ou a
/// principal; o ambiente ainda não sabe em que janela a view está. Fica no Core porque o `EnvironmentValues` é daqui:
/// declarado no UI, o membro ganharia o contexto de extensão no nome.
public struct WithCurrentWindowAction {
    package init() {}

    public func callAsFunction(_ body: (NSWindow?) -> ()) {
        let app = mos_send(mos_class("NSApplication"), "sharedApplication")
        let p = mos_send(app, "keyWindow") ?? mos_send(app, "mainWindow")
        body(p.map { Unmanaged<NSWindow>.fromOpaque($0).takeUnretainedValue() })
    }
}

extension EnvironmentValues {
    public var withCurrentWindow: WithCurrentWindowAction { WithCurrentWindowAction() }
}

// MARK: WithCurrentHostingControllerAction

/// Entrega ao bloco o `UIHostingController` que hospeda a view (SwiftUI de iOSSupport). As views do mOS ficam numa
/// NSHostingView, sem controlador do UIKit, e o bloco recebe `nil`.
public struct WithCurrentHostingControllerAction {
    package init() {}
    public func callAsFunction(_ body: (UIViewController?) -> ()) { body(nil) }
}

extension EnvironmentValues {
    public var withCurrentHostingController: WithCurrentHostingControllerAction { WithCurrentHostingControllerAction() }
}
