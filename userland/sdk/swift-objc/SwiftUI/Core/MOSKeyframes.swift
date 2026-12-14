// mOS — animação por keyframes e por fases do SwiftUICore da Apple (macOS 14), com as assinaturas da Apple:
// Keyframes, KeyframeTrackContent, KeyframeTrack, LinearKeyframe, CubicKeyframe, SpringKeyframe, MoveKeyframe,
// KeyframesBuilder, KeyframeTrackContentBuilder (com Conditional), KeyframeTimeline, KeyframeAnimator e PhaseAnimator.
//
// Os tipos e os inits ficam aqui no módulo Core para os nomes mangled baterem com os da Apple. O corpo de
// KeyframeAnimator e PhaseAnimator (que precisa do TimelineView, do módulo UI) e os modificadores
// View.keyframeAnimator/phaseAnimator ficam em UI/MOSKeyframeAnimator.swift.
//
// A conta: cada KeyframeTrack vira uma lista de segmentos sobre o `animatableData` do valor da trilha. O segmento
// linear segue a UnitCurve; o cúbico é uma spline de Hermite (velocidade dada, senão Catmull-Rom entre os vizinhos); o
// de mola usa a Spring (duração própria ou a de assentamento); o move salta. As trilhas de um KeyframesBuilder correm
// em paralelo, cada uma escrevendo o seu keyPath; a duração da linha do tempo é a da trilha mais longa.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import Foundation

// MARK: - os protocolos

/// Uma descrição de como um valor muda ao longo do tempo, em trilhas de keyframes.
@available(macOS 14.0, *)
public protocol Keyframes<Value> {
    associatedtype Value = Self.Body.Value
    associatedtype Body: Keyframes
    @KeyframesBuilder<Self.Value> var body: Self.Body { get }
    func _resolve(into resolved: inout _ResolvedKeyframes<Self.Value>, initialValue: Self.Value, initialVelocity: Self.Value?)
}

@available(macOS 14.0, *)
extension Keyframes where Self.Value == Self.Body.Value {
    public func _resolve(into resolved: inout _ResolvedKeyframes<Self.Value>, initialValue: Self.Value, initialVelocity: Self.Value?) {
        body._resolve(into: &resolved, initialValue: initialValue, initialVelocity: initialVelocity)
    }
}

@available(macOS 14.0, *)
extension Never: Keyframes {
    public func _resolve(into resolved: inout _ResolvedKeyframes<Never>, initialValue: Never, initialVelocity: Never?) {}
}

/// Uma sequência de keyframes de uma trilha.
@available(macOS 14.0, *)
public protocol KeyframeTrackContent<Value> {
    associatedtype Value: Animatable = Self.Body.Value
    associatedtype Body: KeyframeTrackContent
    @KeyframeTrackContentBuilder<Self.Value> var body: Self.Body { get }
    func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Self.Value>)
}

@available(macOS 14.0, *)
extension KeyframeTrackContent where Self.Value == Self.Body.Value {
    public func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Self.Value>) {
        body._resolve(into: &resolved)
    }
}

// MARK: - o resolvido

/// Os keyframes de uma trilha, já resolvidos em segmentos.
@available(macOS 14.0, *)
public struct _ResolvedKeyframeTrackContent<Value> where Value: Animatable {
    enum Segmento {
        case move(Value.AnimatableData)
        case linear(Value.AnimatableData, Double, UnitCurve)
        case cubico(Value.AnimatableData, Double, Value.AnimatableData?, Value.AnimatableData?)
        case mola(Value.AnimatableData, Double?, Spring, Value.AnimatableData?)
    }
    var segmentos: [Segmento] = []
    init() {}
}

/// As trilhas resolvidas de uma descrição de keyframes: cada uma escreve a sua parte do valor num instante.
@available(macOS 14.0, *)
public struct _ResolvedKeyframes<Value> {
    var trilhas: [(duracao: Double, aplica: (Double, inout Value) -> Void)] = []
    init() {}
    var duracao: Double { trilhas.map { $0.duracao }.max() ?? 0 }
}

/// Uma trilha pronta para amostrar: os pontos (instante, valor-alvo) e o segmento de cada um.
struct _MOSTrilha<V: Animatable> {
    typealias D = V.AnimatableData
    struct Ponto {
        var inicio: Double, fim: Double
        var de: D, para: D
        var seg: _ResolvedKeyframeTrackContent<V>.Segmento
        var v0: D, v1: D
    }
    var pontos: [Ponto] = []
    var inicial: D
    var duracao: Double { pontos.last?.fim ?? 0 }

    static func escala(_ v: D, _ s: Double) -> D { var c = v; c.scale(by: s); return c }

    init(_ r: _ResolvedKeyframeTrackContent<V>, inicial: V, velocidade: V?) {
        self.inicial = inicial.animatableData
        var t = 0.0
        var atual = inicial.animatableData
        // os alvos e os instantes, para as velocidades automáticas das cúbicas
        var alvos: [(D, Double)] = [(atual, 0)]
        var duracoes: [Double] = []
        for s in r.segmentos {
            let (alvo, d): (D, Double)
            switch s {
            case .move(let a): (alvo, d) = (a, 0)
            case .linear(let a, let dd, _): (alvo, d) = (a, max(0, dd))
            case .cubico(let a, let dd, _, _): (alvo, d) = (a, max(0, dd))
            case .mola(let a, let dd, let sp, _): (alvo, d) = (a, max(0, dd ?? sp.settlingDuration))
            }
            duracoes.append(d)
            t += d
            alvos.append((alvo, t))
        }
        let v0Inicial = velocidade?.animatableData ?? .zero
        t = 0
        for (i, s) in r.segmentos.enumerated() {
            let d = duracoes[i]
            let alvo = alvos[i + 1].0
            func auto(_ k: Int) -> D {
                // Catmull-Rom: (p[k+1] - p[k-1]) / (t[k+1] - t[k-1]); nas pontas, zero (ou a velocidade inicial)
                if k == 0 { return v0Inicial }
                guard k + 1 < alvos.count else { return .zero }
                let dt = alvos[k + 1].1 - alvos[k - 1].1
                return dt > 0 ? Self.escala(alvos[k + 1].0 - alvos[k - 1].0, 1 / dt) : .zero
            }
            var v0 = auto(i), v1 = auto(i + 1)
            if case .cubico(_, _, let sv, let ev) = s { v0 = sv ?? v0; v1 = ev ?? v1 }
            if case .mola(_, _, _, let sv) = s { v0 = sv ?? v0 }
            pontos.append(Ponto(inicio: t, fim: t + d, de: atual, para: alvo, seg: s, v0: v0, v1: v1))
            atual = alvo
            t += d
        }
    }

    func valor(_ tempo: Double) -> D {
        guard let ult = pontos.last else { return inicial }
        if tempo >= ult.fim { return ult.para }
        for p in pontos where tempo < p.fim || p.fim == p.inicio && tempo <= p.fim {
            let d = p.fim - p.inicio
            if d <= 0 { return p.para }
            let f = min(1, max(0, (tempo - p.inicio) / d))
            switch p.seg {
            case .move(let a):
                return a
            case .linear(_, _, let curva):
                return p.de + Self.escala(p.para - p.de, curva.value(at: f))
            case .cubico:
                // Hermite: h00 p0 + h10 d m0 + h01 p1 + h11 d m1
                let f2 = f * f, f3 = f2 * f
                let h00 = 2 * f3 - 3 * f2 + 1, h10 = f3 - 2 * f2 + f, h01 = -2 * f3 + 3 * f2, h11 = f3 - f2
                return Self.escala(p.de, h00) + Self.escala(p.v0, h10 * d) + Self.escala(p.para, h01) + Self.escala(p.v1, h11 * d)
            case .mola(_, _, let sp, _):
                let tt = tempo - p.inicio
                return p.de + sp.value(target: p.para - p.de, initialVelocity: p.v0, time: tt)
            }
        }
        return ult.para
    }
}

// MARK: - os keyframes

/// Um keyframe que vai até o valor em linha reta, na curva dada.
@available(macOS 14.0, *)
public struct LinearKeyframe<Value>: KeyframeTrackContent where Value: Animatable {
    let to: Value, duration: TimeInterval, curve: UnitCurve
    public init(_ to: Value, duration: TimeInterval, timingCurve: UnitCurve = .linear) {
        self.to = to; self.duration = duration; self.curve = timingCurve
    }
    public var body: LinearKeyframe<Value> { self }
    public func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Value>) {
        resolved.segmentos.append(.linear(to.animatableData, duration, curve))
    }
    public typealias Body = LinearKeyframe<Value>
}

/// Um keyframe numa curva cúbica suave, com as velocidades dadas ou calculadas pelos vizinhos.
@available(macOS 14.0, *)
public struct CubicKeyframe<Value>: KeyframeTrackContent where Value: Animatable {
    let to: Value, duration: TimeInterval, startVelocity: Value?, endVelocity: Value?
    public init(_ to: Value, duration: TimeInterval, startVelocity: Value? = nil, endVelocity: Value? = nil) {
        self.to = to; self.duration = duration; self.startVelocity = startVelocity; self.endVelocity = endVelocity
    }
    public var body: CubicKeyframe<Value> { self }
    public func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Value>) {
        resolved.segmentos.append(.cubico(to.animatableData, duration, startVelocity?.animatableData, endVelocity?.animatableData))
    }
    public typealias Body = CubicKeyframe<Value>
}

/// Um keyframe que chega ao valor por uma mola.
@available(macOS 14.0, *)
public struct SpringKeyframe<Value>: KeyframeTrackContent where Value: Animatable {
    let to: Value, duration: TimeInterval?, spring: Spring, startVelocity: Value?
    public init(_ to: Value, duration: TimeInterval? = nil, spring: Spring = Spring(), startVelocity: Value? = nil) {
        self.to = to; self.duration = duration; self.spring = spring; self.startVelocity = startVelocity
    }
    public var body: SpringKeyframe<Value> { self }
    public func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Value>) {
        resolved.segmentos.append(.mola(to.animatableData, duration, spring, startVelocity?.animatableData))
    }
    public typealias Body = SpringKeyframe<Value>
}

/// Um keyframe que salta para o valor, sem interpolar.
@available(macOS 14.0, *)
public struct MoveKeyframe<Value>: KeyframeTrackContent where Value: Animatable {
    let to: Value
    public init(_ to: Value) { self.to = to }
    public var body: MoveKeyframe<Value> { self }
    public func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Value>) {
        resolved.segmentos.append(.move(to.animatableData))
    }
    public typealias Body = MoveKeyframe<Value>
}

/// Conteúdos de trilha um depois do outro (o que os builders montam).
struct _MOSKeyframeSequencia<Value: Animatable, A: KeyframeTrackContent, B: KeyframeTrackContent>: KeyframeTrackContent
    where A.Value == Value, B.Value == Value {
    let a: A, b: B
    var body: Self { self }
    func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Value>) {
        a._resolve(into: &resolved)
        b._resolve(into: &resolved)
    }
}

struct _MOSKeyframeLista<Value: Animatable, K: KeyframeTrackContent>: KeyframeTrackContent where K.Value == Value {
    let itens: [K]
    var body: Self { self }
    func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Value>) {
        for k in itens { k._resolve(into: &resolved) }
    }
}

struct _MOSKeyframeVazio<Value: Animatable>: KeyframeTrackContent {
    var body: Self { self }
    func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<Value>) {}
}

// MARK: - KeyframeTrackContentBuilder

@available(macOS 14.0, *)
@resultBuilder
public struct KeyframeTrackContentBuilder<Value> where Value: Animatable {
    public static func buildExpression<K>(_ expression: K) -> K where Value == K.Value, K: KeyframeTrackContent {
        expression
    }

    public static func buildArray(_ components: [some KeyframeTrackContent<Value>]) -> some KeyframeTrackContent<Value> {
        _MOSKeyframeLista(itens: components)
    }

    public static func buildEither<First, Second>(first component: First) -> KeyframeTrackContentBuilder<Value>.Conditional<Value, First, Second>
        where Value == First.Value, First: KeyframeTrackContent, Second: KeyframeTrackContent, First.Value == Second.Value {
        Conditional(storage: .first(component))
    }

    public static func buildEither<First, Second>(second component: Second) -> KeyframeTrackContentBuilder<Value>.Conditional<Value, First, Second>
        where Value == First.Value, First: KeyframeTrackContent, Second: KeyframeTrackContent, First.Value == Second.Value {
        Conditional(storage: .second(component))
    }

    public static func buildPartialBlock<K>(first: K) -> K where Value == K.Value, K: KeyframeTrackContent { first }

    public static func buildPartialBlock(accumulated: some KeyframeTrackContent<Value>,
                                         next: some KeyframeTrackContent<Value>) -> some KeyframeTrackContent<Value> {
        _MOSKeyframeSequencia(a: accumulated, b: next)
    }

    public static func buildBlock() -> some KeyframeTrackContent<Value> { _MOSKeyframeVazio<Value>() }
}

@available(macOS 14.0, *)
extension KeyframeTrackContentBuilder {
    /// Um dos dois conteúdos, conforme o `if` do builder.
    public struct Conditional<ConditionalValue, First, Second>: KeyframeTrackContent
        where ConditionalValue == First.Value, First: KeyframeTrackContent, Second: KeyframeTrackContent, First.Value == Second.Value {
        enum Storage { case first(First), second(Second) }
        let storage: Storage
        public var body: Self { self }
        public func _resolve(into resolved: inout _ResolvedKeyframeTrackContent<ConditionalValue>) {
            switch storage {
            case .first(let f): f._resolve(into: &resolved)
            case .second(let s): s._resolve(into: &resolved)
            }
        }
        public typealias Value = ConditionalValue
    }
}

// MARK: - KeyframeTrack

/// Uma trilha de keyframes sobre uma parte do valor (keyPath) ou sobre ele todo.
@available(macOS 14.0, *)
public struct KeyframeTrack<Root, Value, Content>: Keyframes where Value == Content.Value, Content: KeyframeTrackContent {
    let keyPath: WritableKeyPath<Root, Value>
    let content: Content

    public init(@KeyframeTrackContentBuilder<Root> content: () -> Content) where Root == Value {
        self.keyPath = \Root.self
        self.content = content()
    }

    public init(_ keyPath: WritableKeyPath<Root, Value>, @KeyframeTrackContentBuilder<Value> content: () -> Content) {
        self.keyPath = keyPath
        self.content = content()
    }

    init(_mosKeyPath keyPath: WritableKeyPath<Root, Value>, content: Content) {
        self.keyPath = keyPath
        self.content = content
    }

    public var body: Never { return fatalError("KeyframeTrack não tem corpo") }

    public func _resolve(into resolved: inout _ResolvedKeyframes<Root>, initialValue: Root, initialVelocity: Root?) {
        var r = _ResolvedKeyframeTrackContent<Value>()
        content._resolve(into: &r)
        let trilha = _MOSTrilha<Value>(r, inicial: initialValue[keyPath: keyPath],
                                       velocidade: initialVelocity.map { $0[keyPath: keyPath] })
        let kp = keyPath
        resolved.trilhas.append((trilha.duracao, { t, raiz in raiz[keyPath: kp].animatableData = trilha.valor(t) }))
    }

    public typealias Body = Never
}

/// Trilhas em paralelo (o que o KeyframesBuilder monta com mais de uma).
struct _MOSKeyframesParalelo<Value, A: Keyframes, B: Keyframes>: Keyframes where A.Value == Value, B.Value == Value {
    let a: A, b: B
    var body: Never { return fatalError("trilhas internas não têm corpo") }
    func _resolve(into resolved: inout _ResolvedKeyframes<Value>, initialValue: Value, initialVelocity: Value?) {
        a._resolve(into: &resolved, initialValue: initialValue, initialVelocity: initialVelocity)
        b._resolve(into: &resolved, initialValue: initialValue, initialVelocity: initialVelocity)
    }
}

struct _MOSKeyframesVazio<Value>: Keyframes {
    var body: Never { return fatalError("trilhas internas não têm corpo") }
    func _resolve(into resolved: inout _ResolvedKeyframes<Value>, initialValue: Value, initialVelocity: Value?) {}
}

// MARK: - KeyframesBuilder

@available(macOS 14.0, *)
@resultBuilder
public struct KeyframesBuilder<Value> {
    public static func buildExpression<K>(_ expression: K) -> K where Value == K.Value, K: KeyframeTrackContent {
        expression
    }

    public static func buildArray(_ components: [some KeyframeTrackContent<Value>]) -> some KeyframeTrackContent<Value> {
        _MOSKeyframeLista(itens: components)
    }

    public static func buildEither<First, Second>(first component: First) -> KeyframeTrackContentBuilder<Value>.Conditional<Value, First, Second>
        where Value == First.Value, First: KeyframeTrackContent, Second: KeyframeTrackContent, First.Value == Second.Value {
        KeyframeTrackContentBuilder<Value>.Conditional(storage: .first(component))
    }

    public static func buildEither<First, Second>(second component: Second) -> KeyframeTrackContentBuilder<Value>.Conditional<Value, First, Second>
        where Value == First.Value, First: KeyframeTrackContent, Second: KeyframeTrackContent, First.Value == Second.Value {
        KeyframeTrackContentBuilder<Value>.Conditional(storage: .second(component))
    }

    public static func buildPartialBlock<K>(first: K) -> K where Value == K.Value, K: KeyframeTrackContent { first }

    public static func buildPartialBlock(accumulated: some KeyframeTrackContent<Value>,
                                         next: some KeyframeTrackContent<Value>) -> some KeyframeTrackContent<Value> {
        _MOSKeyframeSequencia(a: accumulated, b: next)
    }

    public static func buildBlock() -> some KeyframeTrackContent<Value> where Value: Animatable { _MOSKeyframeVazio<Value>() }

    public static func buildFinalResult<Content>(_ component: Content) -> KeyframeTrack<Value, Value, Content>
        where Value == Content.Value, Content: KeyframeTrackContent {
        KeyframeTrack(_mosKeyPath: \Value.self, content: component)
    }

    public static func buildExpression<Content>(_ expression: Content) -> Content where Value == Content.Value, Content: Keyframes {
        expression
    }

    public static func buildPartialBlock<Content>(first: Content) -> Content where Value == Content.Value, Content: Keyframes { first }

    public static func buildPartialBlock(accumulated: some Keyframes<Value>, next: some Keyframes<Value>) -> some Keyframes<Value> {
        _MOSKeyframesParalelo(a: accumulated, b: next)
    }

    public static func buildBlock() -> some Keyframes<Value> { _MOSKeyframesVazio<Value>() }

    public static func buildFinalResult<Content>(_ component: Content) -> Content where Value == Content.Value, Content: Keyframes {
        component
    }
}

// MARK: - KeyframeTimeline

/// Uma descrição de keyframes que se amostra em qualquer instante.
@available(macOS 14.0, *)
public struct KeyframeTimeline<Value> {
    let inicial: Value
    let resolvido: _ResolvedKeyframes<Value>

    public init(initialValue: Value, @KeyframesBuilder<Value> content: () -> some Keyframes<Value>) {
        self.init(_mosInicial: initialValue, keyframes: content())
    }

    package init(_mosInicial initialValue: Value, keyframes: some Keyframes<Value>) {
        inicial = initialValue
        var r = _ResolvedKeyframes<Value>()
        keyframes._resolve(into: &r, initialValue: initialValue, initialVelocity: nil)
        resolvido = r
    }

    public var duration: TimeInterval { resolvido.duracao }

    public func value(time: Double) -> Value {
        var v = inicial
        for t in resolvido.trilhas { t.aplica(max(0, time), &v) }
        return v
    }

    public func value(progress: Double) -> Value {
        value(time: min(1, max(0, progress)) * duration)
    }
}

// MARK: - KeyframeAnimator, PhaseAnimator (os tipos; o corpo fica no módulo UI)

/// Um contêiner que anima o conteúdo por keyframes, a cada mudança do gatilho ou em repetição.
@available(macOS 14.0, *)
public struct KeyframeAnimator<Value, KeyframePath, Content> where Value == KeyframePath.Value, KeyframePath: Keyframes, Content: View {
    package let _mosInicial: Value
    package let _mosGatilho: AnyHashable?
    package let _mosRepete: Bool
    package let _mosConteudo: (Value) -> Content
    package let _mosKeyframes: (Value) -> KeyframePath

    nonisolated public init(initialValue: Value, trigger: some Equatable,
                            @ViewBuilder content: @escaping (Value) -> Content,
                            @KeyframesBuilder<Value> keyframes: @escaping (Value) -> KeyframePath) {
        _mosInicial = initialValue
        _mosGatilho = _mosChaveGatilho(trigger)
        _mosRepete = false
        _mosConteudo = content
        _mosKeyframes = keyframes
    }

    nonisolated public init(initialValue: Value, repeating: Bool = true,
                            @ViewBuilder content: @escaping (Value) -> Content,
                            @KeyframesBuilder<Value> keyframes: @escaping (Value) -> KeyframePath) {
        _mosInicial = initialValue
        _mosGatilho = nil
        _mosRepete = repeating
        _mosConteudo = content
        _mosKeyframes = keyframes
    }
}

/// Um contêiner que passa o conteúdo pelas fases dadas, uma animação por fase.
@available(macOS 14.0, *)
public struct PhaseAnimator<Phase, Content> where Phase: Equatable, Content: View {
    package let _mosFases: [Phase]
    package let _mosGatilho: AnyHashable?
    package let _mosConteudo: (Phase) -> Content
    package let _mosAnimacao: (Phase) -> Animation?

    nonisolated public init(_ phases: some Sequence<Phase>, trigger: some Equatable,
                            @ViewBuilder content: @escaping (Phase) -> Content,
                            animation: @escaping (Phase) -> Animation? = { _ in .default }) {
        _mosFases = Array(phases)
        _mosGatilho = _mosChaveGatilho(trigger)
        _mosConteudo = content
        _mosAnimacao = animation
    }

    nonisolated public init(_ phases: some Sequence<Phase>,
                            @ViewBuilder content: @escaping (Phase) -> Content,
                            animation: @escaping (Phase) -> Animation? = { _ in .default }) {
        _mosFases = Array(phases)
        _mosGatilho = nil
        _mosConteudo = content
        _mosAnimacao = animation
    }
}

/// Um gatilho Equatable vira uma chave comparável: o Hashable dele, senão a descrição.
package func _mosChaveGatilho(_ g: some Equatable) -> AnyHashable {
    if let h = g as? any Hashable { return AnyHashable(h) }
    return AnyHashable(String(reflecting: g))
}
#endif
