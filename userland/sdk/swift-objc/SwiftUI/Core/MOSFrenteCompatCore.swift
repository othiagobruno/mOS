// mOS — a parte do SwiftUICore que o Core Data do SwiftUI usa: o `EnvironmentValues.managedObjectContext` e o
// contexto padrão do ambiente. Fica neste módulo porque o EnvironmentValues é dele: o nome mangled sai sem contexto
// de extensão ($s7SwiftUI17EnvironmentValuesV20managedObjectContext...), como no SDK. Os property wrappers estão em
// UI/MOSFrenteCompat.swift. Dentro de `#if canImport(CoreData)`: no build completo o SwiftUI pode compilar antes do
// CoreData.
#if canImport(CoreData)
public import Foundation
public import CoreData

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
