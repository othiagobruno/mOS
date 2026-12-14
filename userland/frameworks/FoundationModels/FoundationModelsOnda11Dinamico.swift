// mOS — FoundationModels (macOS 27): instruções e perfis dinâmicos e as propriedades da sessão.
//   - DynamicInstructions: uma árvore (como as views do SwiftUI) de Instructions, ferramentas, condicionais, ForEach e
//     tipos do app com `body`. A sessão percorre a árvore antes de cada pedido e junta os segmentos e as ferramentas.
//   - DynamicProfile: o perfil da sessão (instruções, modelo, opções de geração, tratamento do histórico e ações em cada
//     etapa), com modificadores como os das views.
//   - SessionProperty / SessionPropertyValues: valores da sessão que a árvore lê enquanto a sessão a avalia (o
//     contexto vai num TaskLocal, como o environment do SwiftUI). Fora de uma sessão, cada SessionProperty usa os
//     seus próprios valores.

import Foundation
import Observation
import Darwin

// MARK: - coleta das instruções

struct ColetaInstrucoes {
    var segmentos: [Transcript.Segment] = []
    var ferramentas: [any Tool] = []
}

/// Os tipos primitivos da árvore sabem pôr o que têm na coleta.
protocol ResolvivelInstrucoes {
    func coletar(_ c: inout ColetaInstrucoes)
}

func coletarInstrucoes<D: DynamicInstructions>(_ d: D, _ c: inout ColetaInstrucoes) {
    if let r = d as? any ResolvivelInstrucoes {
        r.coletar(&c)
        return
    }
    if D.Body.self == Never.self { return }
    coletarInstrucoes(d.body, &c)
}

/// As propriedades da sessão que está avaliando a árvore (como o environment do SwiftUI).
enum ContextoSessao {
    static let local = TaskLocal<SessionPropertyValues?>(wrappedValue: nil)
    static var valores: SessionPropertyValues? { local.get() }
}

/// Trava simples (o Foundation Swift do mOS não tem NSLock).
final class TravaFMOnda11: @unchecked Sendable {
    private let m: UnsafeMutablePointer<pthread_mutex_t>

    init() {
        m = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
        m.initialize(to: pthread_mutex_t())
        pthread_mutex_init(m, nil)
    }

    deinit {
        pthread_mutex_destroy(m)
        m.deinitialize(count: 1)
        m.deallocate()
    }

    func withLock<T>(_ corpo: () throws -> T) rethrows -> T {
        pthread_mutex_lock(m)
        defer { pthread_mutex_unlock(m) }
        return try corpo()
    }
}

// MARK: - DynamicInstructions

public protocol DynamicInstructions {
    associatedtype Body: DynamicInstructions
    @DynamicInstructionsBuilder var body: Self.Body { get }
}

public struct AnyDynamicInstructions: DynamicInstructions {
    let base: any DynamicInstructions

    public init(_ dynamicInstructions: any DynamicInstructions) {
        if let a = dynamicInstructions as? AnyDynamicInstructions {
            base = a.base
        } else {
            base = dynamicInstructions
        }
    }

    public typealias Body = Never
}

extension AnyDynamicInstructions: ResolvivelInstrucoes {
    func coletar(_ c: inout ColetaInstrucoes) {
        func abrir<D: DynamicInstructions>(_ d: D) { coletarInstrucoes(d, &c) }
        abrir(base)
    }
}

extension AnyDynamicInstructions {
    public init(erasing dynamicInstructions: some DynamicInstructions) {
        self.init(dynamicInstructions)
    }

    public var body: Never {
        preconditionFailure("AnyDynamicInstructions é primitivo: a sessão não lê o body dele")
    }
}

@resultBuilder public struct DynamicInstructionsBuilder {}

/// Uma ferramenta dentro da árvore de instruções.
struct FerramentaDinamica: DynamicInstructions, ResolvivelInstrucoes {
    let ferramenta: any Tool

    var body: Never { preconditionFailure("ferramenta é primitiva na árvore de instruções") }

    func coletar(_ c: inout ColetaInstrucoes) { c.ferramentas.append(ferramenta) }

    typealias Body = Never
}

extension DynamicInstructionsBuilder {
    public static func buildExpression<T>(_ expression: T) -> some DynamicInstructions where T: Tool {
        FerramentaDinamica(ferramenta: expression)
    }

    public static func buildExpression<T>(_ expression: T) -> T where T: DynamicInstructions {
        expression
    }

    public static func buildExpression(_ tools: [any Tool]) -> some DynamicInstructions {
        DynamicInstructionsForEach(tools, id: \.name) { tool in
            AnyDynamicInstructions(FerramentaDinamica(ferramenta: tool))
        }
    }

    @_disfavoredOverload
    public static func buildBlock<each Content>(_ contents: repeat each Content) -> TupleDynamicInstructions<repeat each Content>
        where repeat each Content: DynamicInstructions {
        TupleDynamicInstructions(repeat each contents)
    }

    public static func buildBlock<T>(_ content: T) -> T where T: DynamicInstructions {
        content
    }

    public static func buildBlock() -> EmptyDynamicInstructions {
        EmptyDynamicInstructions()
    }

    public static func buildEither<TrueContent, FalseContent>(first content: TrueContent)
        -> ConditionalDynamicInstructions<TrueContent, FalseContent>
        where TrueContent: DynamicInstructions, FalseContent: DynamicInstructions {
        ConditionalDynamicInstructions(.trueContent(content))
    }

    public static func buildEither<TrueContent, FalseContent>(second content: FalseContent)
        -> ConditionalDynamicInstructions<TrueContent, FalseContent>
        where TrueContent: DynamicInstructions, FalseContent: DynamicInstructions {
        ConditionalDynamicInstructions(.falseContent(content))
    }

    public static func buildOptional<Content>(_ content: Content?) -> Content? where Content: DynamicInstructions {
        content
    }

    public static func buildLimitedAvailability(_ content: some DynamicInstructions) -> AnyDynamicInstructions {
        AnyDynamicInstructions(content)
    }
}

public struct TupleDynamicInstructions<each Content>: DynamicInstructions where repeat each Content: DynamicInstructions {
    let conteudos: (repeat each Content)

    public init(_ contents: repeat each Content) {
        conteudos = (repeat each contents)
    }

    public typealias Body = Never
}

extension TupleDynamicInstructions {
    public var body: Never { preconditionFailure("TupleDynamicInstructions é primitivo: a sessão não lê o body dele") }
}

extension TupleDynamicInstructions: ResolvivelInstrucoes {
    func coletar(_ c: inout ColetaInstrucoes) {
        for item in repeat each conteudos {
            coletarInstrucoes(item, &c)
        }
    }
}

public struct ConditionalDynamicInstructions<TrueContent, FalseContent>: DynamicInstructions
    where TrueContent: DynamicInstructions, FalseContent: DynamicInstructions {
    let ramo: ConditionalDynamicInstructions<TrueContent, FalseContent>.Branch

    public init(_ branch: ConditionalDynamicInstructions<TrueContent, FalseContent>.Branch) {
        ramo = branch
    }

    public typealias Body = Never
}

extension ConditionalDynamicInstructions {
    public enum Branch {
        case trueContent(TrueContent)
        case falseContent(FalseContent)
    }
}

extension ConditionalDynamicInstructions {
    public var body: Never { preconditionFailure("ConditionalDynamicInstructions é primitivo: a sessão não lê o body dele") }
}

extension ConditionalDynamicInstructions: ResolvivelInstrucoes {
    func coletar(_ c: inout ColetaInstrucoes) {
        switch ramo {
        case .trueContent(let t): coletarInstrucoes(t, &c)
        case .falseContent(let f): coletarInstrucoes(f, &c)
        }
    }
}

extension Optional: DynamicInstructions where Wrapped: DynamicInstructions {
    public var body: Never { preconditionFailure("Optional é primitivo na árvore de instruções") }

    public typealias Body = Never
}

extension Optional: ResolvivelInstrucoes where Wrapped: DynamicInstructions {
    func coletar(_ c: inout ColetaInstrucoes) {
        if let w = self { coletarInstrucoes(w, &c) }
    }
}

extension Never: DynamicInstructions {
    public var body: Never {
        preconditionFailure("Never não tem body")
    }

    public typealias Body = Never
}

public struct EmptyDynamicInstructions: DynamicInstructions, Sendable {
    public init() {}

    public typealias Body = Never
}

extension EmptyDynamicInstructions {
    public var body: Never { preconditionFailure("EmptyDynamicInstructions é primitivo: a sessão não lê o body dele") }
}

extension EmptyDynamicInstructions: ResolvivelInstrucoes {
    /// Não acrescenta nada.
    func coletar(_ c: inout ColetaInstrucoes) {}
}

public struct DynamicInstructionsForEach<Data, ID, Content>: DynamicInstructions
    where Data: RandomAccessCollection, ID: Hashable, Content: DynamicInstructions {
    let dados: Data
    let conteudo: (Data.Element) -> Content

    public typealias Body = Never
}

extension DynamicInstructionsForEach {
    public var body: Never { preconditionFailure("DynamicInstructionsForEach é primitivo: a sessão não lê o body dele") }
}

extension DynamicInstructionsForEach {
    public init(_ data: Data, id: KeyPath<Data.Element, ID>,
                @DynamicInstructionsBuilder content: @escaping (Data.Element) -> Content) {
        _ = id
        self.dados = data
        self.conteudo = content
    }
}

extension DynamicInstructionsForEach where ID == Data.Element.ID, Data.Element: Identifiable {
    public init(_ data: Data, @DynamicInstructionsBuilder content: @escaping (Data.Element) -> Content) {
        self.dados = data
        self.conteudo = content
    }
}

extension DynamicInstructionsForEach: ResolvivelInstrucoes {
    func coletar(_ c: inout ColetaInstrucoes) {
        for e in dados { coletarInstrucoes(conteudo(e), &c) }
    }
}

extension DynamicInstructions {
    public typealias ForEach = DynamicInstructionsForEach
}

/// As instruções fixas como folha da árvore.
struct FolhaInstrucoes: DynamicInstructions, ResolvivelInstrucoes {
    let segmentos: [Transcript.Segment]

    var body: Never { preconditionFailure("folha de instruções é primitiva") }

    func coletar(_ c: inout ColetaInstrucoes) { c.segmentos += segmentos }

    typealias Body = Never
}

extension Instructions: DynamicInstructions {
    public var body: some DynamicInstructions {
        FolhaInstrucoes(segmentos: segmentos)
    }
}

// MARK: - DynamicProfile

/// O perfil depois de percorrido: o que a sessão usa.
struct PerfilResolvido {
    var instrucoes: AnyDynamicInstructions?
    var modelo: (any LanguageModel)?
    var temperatura: Double?
    var amostragem: GenerationOptions.SamplingMode?
    var maximoDeTokens: Int?
    var raciocinio: ContextOptions.ReasoningLevel?
    var modoFerramentas: GenerationOptions.ToolCallingMode?
    var politica: TranscriptErrorHandlingPolicy?
    var transformaHistorico: (([Transcript.Entry]) -> [Transcript.Entry])?
    var aoPrompt: [(Transcript.Prompt) async throws -> Void] = []
    var aoResponder: [(Transcript.Response) async throws -> Void] = []
    var aoRaciocinio: [(Transcript.Reasoning) async throws -> Void] = []
    var aoChamarFerramenta: [(Transcript.ToolCall) async throws -> Void] = []
    var aoSairFerramenta: [(Transcript.ToolCall, Transcript.ToolOutput) async throws -> Void] = []
    var aoAtivar: [@isolated(any) () async -> Void] = []
    var aoDesativar: [@isolated(any) () async -> Void] = []
}

protocol ResolvivelPerfil {
    func resolver(_ r: inout PerfilResolvido)
}

func resolverPerfil<P: LanguageModelSession.DynamicProfile>(_ p: P, _ r: inout PerfilResolvido) {
    if let x = p as? any ResolvivelPerfil {
        x.resolver(&r)
        return
    }
    if P.Body.self == Never.self { return }
    resolverPerfil(p.body, &r)
}

extension LanguageModelSession {
    public protocol DynamicProfile {
        associatedtype Body: LanguageModelSession.DynamicProfile
        @LanguageModelSession.DynamicProfileBuilder var body: Self.Body { get }
    }

    public struct AnyDynamicProfile: LanguageModelSession.DynamicProfile {
        let base: any LanguageModelSession.DynamicProfile

        public init(_ dynamicProfile: any LanguageModelSession.DynamicProfile) {
            if let a = dynamicProfile as? AnyDynamicProfile {
                base = a.base
            } else {
                base = dynamicProfile
            }
        }

        public typealias Body = Never
    }

    public struct Profile: LanguageModelSession.DynamicProfile {
        let instrucoes: AnyDynamicInstructions

        public typealias Body = Never
    }
}

extension LanguageModelSession.AnyDynamicProfile: ResolvivelPerfil {
    func resolver(_ r: inout PerfilResolvido) {
        func abrir<P: LanguageModelSession.DynamicProfile>(_ p: P) { resolverPerfil(p, &r) }
        abrir(base)
    }
}

extension LanguageModelSession.AnyDynamicProfile {
    public var body: Never { preconditionFailure("AnyDynamicProfile é primitivo: a sessão não lê o body dele") }

    public init(erasing dynamicProfile: some LanguageModelSession.DynamicProfile) {
        self.init(dynamicProfile)
    }
}

extension LanguageModelSession.Profile {
    public init(@DynamicInstructionsBuilder _ dynamicInstructions: () -> some DynamicInstructions) {
        instrucoes = AnyDynamicInstructions(dynamicInstructions())
    }

    public var body: Never { preconditionFailure("Profile é primitivo: a sessão não lê o body dele") }
}

extension LanguageModelSession.Profile: ResolvivelPerfil {
    func resolver(_ r: inout PerfilResolvido) { r.instrucoes = instrucoes }
}

extension LanguageModelSession {
    public struct ConditionalDynamicProfile<TrueContent, FalseContent>: LanguageModelSession.DynamicProfile
        where TrueContent: LanguageModelSession.DynamicProfile, FalseContent: LanguageModelSession.DynamicProfile {
        @usableFromInline
        internal var branch: LanguageModelSession.ConditionalDynamicProfile<TrueContent, FalseContent>.Branch

        @usableFromInline
        internal init(_ branch: LanguageModelSession.ConditionalDynamicProfile<TrueContent, FalseContent>.Branch) {
            self.branch = branch
        }

        public typealias Body = Never
    }
}

extension LanguageModelSession.ConditionalDynamicProfile {
    @usableFromInline
    internal enum Branch {
        case trueContent(TrueContent)
        case falseContent(FalseContent)
    }
}

extension LanguageModelSession.ConditionalDynamicProfile {
    public var body: Never { preconditionFailure("ConditionalDynamicProfile é primitivo: a sessão não lê o body dele") }
}

extension LanguageModelSession.ConditionalDynamicProfile: ResolvivelPerfil {
    func resolver(_ r: inout PerfilResolvido) {
        switch branch {
        case .trueContent(let t): resolverPerfil(t, &r)
        case .falseContent(let f): resolverPerfil(f, &r)
        }
    }
}

extension LanguageModelSession {
    @resultBuilder public struct DynamicProfileBuilder {}
}

extension LanguageModelSession.DynamicProfileBuilder {
    public static func buildBlock<T>(_ content: T) -> T where T: LanguageModelSession.DynamicProfile {
        content
    }

    public static func buildEither<TrueContent, FalseContent>(first content: TrueContent)
        -> LanguageModelSession.ConditionalDynamicProfile<TrueContent, FalseContent>
        where TrueContent: LanguageModelSession.DynamicProfile, FalseContent: LanguageModelSession.DynamicProfile {
        LanguageModelSession.ConditionalDynamicProfile(.trueContent(content))
    }

    public static func buildEither<TrueContent, FalseContent>(second content: FalseContent)
        -> LanguageModelSession.ConditionalDynamicProfile<TrueContent, FalseContent>
        where TrueContent: LanguageModelSession.DynamicProfile, FalseContent: LanguageModelSession.DynamicProfile {
        LanguageModelSession.ConditionalDynamicProfile(.falseContent(content))
    }

    public static func buildLimitedAvailability(_ component: some LanguageModelSession.DynamicProfile)
        -> LanguageModelSession.AnyDynamicProfile {
        LanguageModelSession.AnyDynamicProfile(component)
    }
}

extension LanguageModelSession.DynamicProfile {
    public typealias Profile = LanguageModelSession.Profile
    public typealias DynamicProfile = LanguageModelSession.DynamicProfile
}

extension Never: LanguageModelSession.DynamicProfile {}

extension LanguageModelSession {
    public protocol DynamicProfileModifier {
        associatedtype Body: LanguageModelSession.DynamicProfile
        @LanguageModelSession.DynamicProfileBuilder func body(content: Self.Content) -> Self.Body
        typealias Content = LanguageModelSession.DynamicProfileModifierContent<Self>
    }

    public struct DynamicProfileModifierContent<Modifier>: LanguageModelSession.DynamicProfile
        where Modifier: LanguageModelSession.DynamicProfileModifier {
        let base: LanguageModelSession.AnyDynamicProfile

        public typealias Body = Never
    }

    public struct ModifiedDynamicProfile<Content, Modifier>: LanguageModelSession.DynamicProfile
        where Content: LanguageModelSession.DynamicProfile, Modifier: LanguageModelSession.DynamicProfileModifier {
        let conteudo: Content
        let modificador: Modifier

        public typealias Body = Never
    }
}

extension LanguageModelSession.DynamicProfileModifierContent {
    public var body: Never { preconditionFailure("DynamicProfileModifierContent é primitivo: a sessão não lê o body dele") }
}

extension LanguageModelSession.DynamicProfileModifierContent: ResolvivelPerfil {
    func resolver(_ r: inout PerfilResolvido) { base.resolver(&r) }
}

extension LanguageModelSession.ModifiedDynamicProfile {
    public var body: Never { preconditionFailure("ModifiedDynamicProfile é primitivo: a sessão não lê o body dele") }
}

extension LanguageModelSession.ModifiedDynamicProfile: ResolvivelPerfil {
    func resolver(_ r: inout PerfilResolvido) {
        let c = LanguageModelSession.DynamicProfileModifierContent<Modifier>(base: .init(conteudo))
        resolverPerfil(modificador.body(content: c), &r)
    }
}

/// Um perfil com um ajuste: o ajuste vale como padrão e o perfil de dentro pode trocar o mesmo valor (como o
/// environment do SwiftUI, o modificador mais próximo vence). As ações se somam.
struct PerfilAjustado<Base: LanguageModelSession.DynamicProfile>: LanguageModelSession.DynamicProfile, ResolvivelPerfil {
    let base: Base
    let ajuste: (inout PerfilResolvido) -> Void

    var body: Never { preconditionFailure("perfil ajustado é primitivo") }

    func resolver(_ r: inout PerfilResolvido) {
        ajuste(&r)
        resolverPerfil(base, &r)
    }

    typealias Body = Never
}

extension LanguageModelSession.DynamicProfile {
    public func modifier<Modifier>(_ modifier: Modifier) -> some LanguageModelSession.DynamicProfile
        where Modifier: LanguageModelSession.DynamicProfileModifier {
        LanguageModelSession.ModifiedDynamicProfile(conteudo: self, modificador: modifier)
    }
}

extension LanguageModelSession.DynamicProfile {
    func ajustado(_ f: @escaping (inout PerfilResolvido) -> Void) -> PerfilAjustado<Self> {
        PerfilAjustado(base: self, ajuste: f)
    }

    public func model(_ model: any LanguageModel) -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.modelo = model }
    }

    public func model(_ model: some LanguageModel) -> some LanguageModelSession.DynamicProfile {
        let m: any LanguageModel = model
        return ajustado { $0.modelo = m }
    }

    public func temperature(_ temperature: Double?) -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.temperatura = temperature }
    }

    public func samplingMode(_ samplingMode: GenerationOptions.SamplingMode?) -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.amostragem = samplingMode }
    }

    public func maximumResponseTokens(_ maximumResponseTokens: Int?) -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.maximoDeTokens = maximumResponseTokens }
    }

    public func reasoningLevel(_ reasoningLevel: ContextOptions.ReasoningLevel?) -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.raciocinio = reasoningLevel }
    }

    public func toolCallingMode(_ toolCallingMode: GenerationOptions.ToolCallingMode?) -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.modoFerramentas = toolCallingMode }
    }

    public func historyTransform(_ transform: @escaping ([Transcript.Entry]) -> [Transcript.Entry])
        -> some LanguageModelSession.DynamicProfile {
        ajustado { r in
            if let antes = r.transformaHistorico {
                r.transformaHistorico = { transform(antes($0)) }
            } else {
                r.transformaHistorico = transform
            }
        }
    }

    public func transcriptErrorHandlingPolicy(_ transcriptErrorHandlingPolicy: TranscriptErrorHandlingPolicy?)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.politica = transcriptErrorHandlingPolicy }
    }

    public func onPrompt(@_inheritActorContext perform action: nonisolated(nonsending) sending @escaping (Transcript.Prompt) async throws -> Void)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.aoPrompt.append(action) }
    }

    public func onResponse(@_inheritActorContext perform action: nonisolated(nonsending) sending @escaping (Transcript.Response) async throws -> Void)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.aoResponder.append(action) }
    }

    public func onReasoning(@_inheritActorContext perform action: nonisolated(nonsending) sending @escaping (Transcript.Reasoning) async throws -> Void)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.aoRaciocinio.append(action) }
    }

    public func onToolCall(@_inheritActorContext perform action: nonisolated(nonsending) sending @escaping (Transcript.ToolCall) async throws -> Void)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.aoChamarFerramenta.append(action) }
    }

    public func onToolOutput(@_inheritActorContext perform action: nonisolated(nonsending) sending @escaping (Transcript.ToolCall, Transcript.ToolOutput) async throws -> Void)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.aoSairFerramenta.append(action) }
    }

    public func onActivate(@_inheritActorContext perform action: sending @escaping @isolated(any) () async -> Void)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.aoAtivar.append(action) }
    }

    public func onDeactivate(@_inheritActorContext perform action: sending @escaping @isolated(any) () async -> Void)
        -> some LanguageModelSession.DynamicProfile {
        ajustado { $0.aoDesativar.append(action) }
    }
}

extension LanguageModelSession.DynamicProfileModifier {
    public typealias DynamicProfile = LanguageModelSession.DynamicProfile
}

// MARK: - propriedades da sessão

extension LanguageModelSession {
    @propertyWrapper public struct SessionProperty<Value> {
        let caminho: ReferenceWritableKeyPath<SessionPropertyValues, Value>
        let reserva: SessionPropertyValues

        public var wrappedValue: Value {
            get { (ContextoSessao.valores ?? reserva)[keyPath: caminho] }
            nonmutating set { (ContextoSessao.valores ?? reserva)[keyPath: caminho] = newValue }
        }

        public init(_ keyPath: ReferenceWritableKeyPath<SessionPropertyValues, Value>) {
            caminho = keyPath
            reserva = SessionPropertyValues(sessao: nil)
        }
    }
}

extension LanguageModelSession.SessionProperty: @unchecked Sendable where Value: Sendable {}

extension DynamicInstructions {
    public typealias SessionProperty = LanguageModelSession.SessionProperty
}

extension Tool {
    public typealias SessionProperty = LanguageModelSession.SessionProperty
}

extension LanguageModelSession.DynamicProfile {
    public typealias SessionProperty = LanguageModelSession.SessionProperty
}

extension LanguageModelSession.DynamicProfileModifier {
    public typealias SessionProperty = LanguageModelSession.SessionProperty
}

public protocol SessionPropertyKey: SendableMetatype {
    associatedtype Value
    static var defaultValue: Self.Value { get }
}

public final class SessionPropertyValues: @unchecked Sendable {
    weak var sessao: LanguageModelSession?
    let trava = TravaFMOnda11()
    var valores: [ObjectIdentifier: Any] = [:]
    /// o histórico de valores sem sessão (SessionProperty fora de uma sessão)
    var historicoProprio = Transcript.HistoryView()

    init(sessao: LanguageModelSession?) {
        self.sessao = sessao
    }
}

extension SessionPropertyValues {
    /// As entradas da sessão como HistoryView; escrever troca as entradas da sessão.
    public final var history: Transcript.HistoryView {
        get {
            if let s = sessao { return s._transcript.history }
            return trava.withLock { historicoProprio }
        }
        set {
            if let s = sessao {
                s._transcript.history = newValue
            } else {
                trava.withLock { historicoProprio = newValue }
            }
        }
    }
}

extension SessionPropertyValues {
    @inline(__always) public final subscript<K>(key: K.Type) -> K.Value where K: SessionPropertyKey {
        get {
            trava.withLock { valores[ObjectIdentifier(key)] as? K.Value } ?? K.defaultValue
        }
        set {
            trava.withLock { valores[ObjectIdentifier(key)] = newValue }
        }
        _modify {
            var v = self[key]
            yield &v
            self[key] = v
        }
    }
}

extension SessionPropertyValues: Observation.Observable {}
