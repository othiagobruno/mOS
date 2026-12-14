// mOS — o corpo do KeyframeAnimator e do PhaseAnimator (os tipos estão em Core/MOSKeyframes.swift) e os modificadores
// View.keyframeAnimator e View.phaseAnimator, com as assinaturas da Apple.
//
// KeyframeAnimator: um TimelineView(.animation) amostra a KeyframeTimeline desde o instante do gatilho (ou em laço,
// com `repeating`); fora da animação o conteúdo recebe o valor inicial (antes do primeiro gatilho) ou o final, e a
// linha do tempo fica pausada.
// PhaseAnimator: cada fase entra com withAnimation(animation(fase)); a próxima vem depois de um passo fixo de 0,35 s
// (a duração típica do .default), porque o upstream não mede o fim de uma animação. Sem gatilho as fases giram sem
// parar; com gatilho, cada mudança dele passa por todas e volta à primeira.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
public import Foundation
package import OpenAttributeGraphShims

// MARK: - KeyframeAnimator

@available(macOS 14.0, *)
extension KeyframeAnimator: View {
    nonisolated public var body: some View {
        _MOSKeyframeHost(animador: self)
    }
}

private struct _MOSKeyframeHost<Value, KeyframePath: Keyframes, Content: View>: View where KeyframePath.Value == Value {
    let animador: KeyframeAnimator<Value, KeyframePath, Content>
    @State private var inicio: Date?
    @State private var terminou = false

    var body: some View {
        let rodando = inicio != nil
        return TimelineView(.animation(paused: !rodando)) { ctx in
            animador._mosConteudo(valor(em: ctx.date))
        }
        .onAppear { if animador._mosRepete { inicio = Date() } }
        .onChange(of: animador._mosGatilho) { _, _ in comeca() }
    }

    private func linha() -> KeyframeTimeline<Value> {
        KeyframeTimeline(_mosInicial: animador._mosInicial, keyframes: animador._mosKeyframes(animador._mosInicial))
    }

    private func valor(em data: Date) -> Value {
        guard let inicio else {
            return terminou ? linha().value(progress: 1) : animador._mosInicial
        }
        let l = linha()
        var t = data.timeIntervalSince(inicio)
        if animador._mosRepete, l.duration > 0 { t = t.truncatingRemainder(dividingBy: l.duration) }
        return l.value(time: t)
    }

    private func comeca() {
        let agora = Date()
        inicio = agora
        terminou = false
        let d = linha().duration
        DispatchQueue.main.asyncAfter(deadline: .now() + d + 0.02) {
            if inicio == agora {
                inicio = nil
                terminou = true
            }
        }
    }
}

@available(macOS 14.0, *)
extension View {
    /// Anima o conteúdo por keyframes a cada mudança de `trigger`.
    nonisolated public func keyframeAnimator<Value>(
        initialValue: Value, trigger: some Equatable,
        @ViewBuilder content: @escaping @Sendable (PlaceholderContentView<Self>, Value) -> some View,
        @KeyframesBuilder<Value> keyframes: @escaping (Value) -> some Keyframes<Value>
    ) -> some View {
        modifier(_MOSPlaceholderModifier<Self, _>(result: KeyframeAnimator(
            initialValue: initialValue, trigger: trigger,
            content: { v in content(PlaceholderContentView(), v) }, keyframes: keyframes)))
    }

    /// Anima o conteúdo por keyframes em laço (ou uma vez, com `repeating: false`).
    nonisolated public func keyframeAnimator<Value>(
        initialValue: Value, repeating: Bool = true,
        @ViewBuilder content: @escaping @Sendable (PlaceholderContentView<Self>, Value) -> some View,
        @KeyframesBuilder<Value> keyframes: @escaping (Value) -> some Keyframes<Value>
    ) -> some View {
        modifier(_MOSPlaceholderModifier<Self, _>(result: KeyframeAnimator(
            initialValue: initialValue, repeating: repeating,
            content: { v in content(PlaceholderContentView(), v) }, keyframes: keyframes)))
    }
}

// MARK: - PhaseAnimator

@available(macOS 14.0, *)
extension PhaseAnimator: View {
    nonisolated public var body: some View {
        _MOSPhaseHost(animador: self)
    }
}

private struct _MOSPhaseHost<Phase: Equatable, Content: View>: View {
    let animador: PhaseAnimator<Phase, Content>
    @State private var indice = 0
    @State private var rodada = 0

    static var passo: Double { 0.35 }

    var body: some View {
        let fases = animador._mosFases
        let fase = fases.isEmpty ? nil : fases[min(indice, fases.count - 1)]
        return Group {
            if let fase { animador._mosConteudo(fase) }
        }
        .onAppear { if animador._mosGatilho == nil { agenda(rodada, ciclico: true) } }
        .onChange(of: animador._mosGatilho) { _, _ in
            rodada += 1
            indice = 0
            agenda(rodada, ciclico: false)
        }
    }

    private func agenda(_ r: Int, ciclico: Bool) {
        let n = animador._mosFases.count
        guard n > 1 else { return }
        DispatchQueue.main.asyncAfter(deadline: .now() + Self.passo) {
            guard rodada == r else { return }
            let proximo = (indice + 1) % n
            withAnimation(animador._mosAnimacao(animador._mosFases[proximo])) { indice = proximo }
            if ciclico || proximo != 0 { agenda(r, ciclico: ciclico) }
        }
    }
}

@available(macOS 14.0, *)
extension View {
    /// Passa o conteúdo pelas fases a cada mudança de `trigger`.
    nonisolated public func phaseAnimator<Phase>(
        _ phases: some Sequence<Phase>, trigger: some Equatable,
        @ViewBuilder content: @escaping (PlaceholderContentView<Self>, Phase) -> some View,
        animation: @escaping (Phase) -> Animation? = { _ in .default }
    ) -> some View where Phase: Equatable {
        modifier(_MOSPlaceholderModifier<Self, _>(result: PhaseAnimator(
            phases, trigger: trigger, content: { p in content(PlaceholderContentView(), p) }, animation: animation)))
    }

    /// Passa o conteúdo pelas fases sem parar.
    nonisolated public func phaseAnimator<Phase>(
        _ phases: some Sequence<Phase>,
        @ViewBuilder content: @escaping (PlaceholderContentView<Self>, Phase) -> some View,
        animation: @escaping (Phase) -> Animation? = { _ in .default }
    ) -> some View where Phase: Equatable {
        modifier(_MOSPlaceholderModifier<Self, _>(result: PhaseAnimator(
            phases, content: { p in content(PlaceholderContentView(), p) }, animation: animation)))
    }
}

/// O PlaceholderContentView<V> de dentro do animador mostra a view original: o modificador empurra o corpo dele (a
/// view a que o modificador foi aplicado) como o corpo do placeholder, como o transaction(body:) do upstream.
private struct _MOSPlaceholderModifier<Value, V: View>: MultiViewModifier, PrimitiveViewModifier {
    var result: V

    nonisolated static func _makeView(modifier: _GraphValue<Self>, inputs: _ViewInputs,
                                      body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        var inputs = inputs
        inputs.pushModifierBody(PlaceholderContentView<Value>.self, body: body)
        return V._makeView(view: modifier[offset: { .of(&$0.result) }], inputs: inputs)
    }
}
#endif
