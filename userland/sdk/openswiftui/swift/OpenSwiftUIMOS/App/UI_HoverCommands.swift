// mOS — onHover(perform:)/_HoverRegionModifier e onExitCommand(perform:) do SwiftUI.framework, com as assinaturas
// da Apple.
//  - Hover: o _HoverRegionModifier (@frozen, só o callback, como na Apple) leva o grafo a _MOSHoverTracker, que
//    guarda o quadro global da view (GeometryReader) num registro; MOSHoverInput compara cada posição do ponteiro
//    que o roteador de eventos recebe (App/MOSEvents.swift) com os quadros e avisa entrada/saída. Hoje o canvas do
//    AppKit do mOS só entrega a posição em clique, arrasto e soltura; com o mouseMoved: no canvas
//    (MOS_INPUT_MOUSE_MOVED, userland/libsystem/swiftbridge_input.c) o hover passa a seguir o ponteiro livre.
//  - Comando de saída: Esc que nenhum controle focado tratou roda o onExitCommand mais recente da hierarquia
//    visível (MOSCommandInput, consultado pelo roteador de eventos), como o cancelOperation: do macOS.
public import Foundation
public import OpenSwiftUICore

// MARK: - hover

@available(macOS 10.15, *)
extension View {
    /// Roda `action` com `true` quando o ponteiro entra no quadro da view e com `false` quando sai.
    @inlinable
    public func onHover(perform action: @escaping (Bool) -> Void) -> some View {
        modifier(_HoverRegionModifier(action))
    }
}

@available(macOS 10.15, *)
@frozen
public struct _HoverRegionModifier: ViewModifier {
    public let callback: (Bool) -> Void

    @inlinable
    public init(_ callback: @escaping (Bool) -> Void) {
        self.callback = callback
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_HoverRegionModifier>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        _MOSHoverTracker._makeView(modifier: modifier[\._mosTracker], inputs: inputs, body: body)
    }

    nonisolated public static func _makeViewList(
        modifier: _GraphValue<_HoverRegionModifier>,
        inputs: _ViewListInputs,
        body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs
    ) -> _ViewListOutputs {
        _MOSHoverTracker._makeViewList(modifier: modifier[\._mosTracker], inputs: inputs, body: body)
    }

    public typealias Body = Never

    nonisolated var _mosTracker: _MOSHoverTracker { _MOSHoverTracker(callback: callback) }
}

/// Uma região de hover registrada: quadro global atual, se o ponteiro está dentro e o callback.
final class _MOSHoverRegion {
    var frame = CGRect.zero
    var inside = false
    var callback: (Bool) -> Void = { _ in }

    func place(_ frame: CGRect) {
        self.frame = frame
        MOSHoverInput.register(self)
    }

    func leave() {
        MOSHoverInput.unregister(self)
        if inside {
            inside = false
            callback(false)
        }
    }
}

/// O corpo do _HoverRegionModifier: o conteúdo com um GeometryReader de fundo que mantém o quadro registrado.
struct _MOSHoverTracker: ViewModifier {
    var callback: (Bool) -> Void
    @State private var region = _MOSHoverRegion()

    func body(content: Content) -> some View {
        let region = region
        region.callback = callback
        return content
            .background(GeometryReader { proxy in
                let _ = region.place(proxy.frame(in: .global))
                Color.clear
            })
            .onDisappear { region.leave() }
    }
}

/// O registro das regiões de hover; o roteador de eventos manda cada posição do ponteiro (coordenadas do canvas,
/// que são as globais do host do mOS).
enum MOSHoverInput {
    private struct WeakRegion { weak var value: _MOSHoverRegion? }
    nonisolated(unsafe) private static var regions: [ObjectIdentifier: WeakRegion] = [:]

    static func register(_ region: _MOSHoverRegion) {
        regions[ObjectIdentifier(region)] = WeakRegion(value: region)
    }

    static func unregister(_ region: _MOSHoverRegion) {
        regions[ObjectIdentifier(region)] = nil
    }

    /// O ponteiro está em `location`: avisa as regiões em que ele entrou ou de que saiu.
    static func pointerMoved(_ location: CGPoint) {
        var gone: [ObjectIdentifier] = []
        var changed: [(_MOSHoverRegion, Bool)] = []
        for (id, weakRegion) in regions {
            guard let region = weakRegion.value else { gone.append(id); continue }
            let now = region.frame.contains(location)
            if now != region.inside {
                region.inside = now
                changed.append((region, now))
            }
        }
        for id in gone { regions[id] = nil }
        // saídas antes das entradas, como o NSTrackingArea ao passar de uma view para a vizinha
        for (region, now) in changed where !now { region.callback(false) }
        for (region, now) in changed where now { region.callback(true) }
    }

    /// O ponteiro saiu do canvas: todas as regiões ficam de fora.
    static func pointerExited() {
        for weakRegion in regions.values {
            guard let region = weakRegion.value, region.inside else { continue }
            region.inside = false
            region.callback(false)
        }
    }
}

// MARK: - comando de saída

@available(macOS 10.15, *)
extension View {
    /// Roda `action` quando o usuário pede para sair (Esc) com esta view na tela e nenhum controle focado
    /// tratou a tecla. `nil` não registra nada.
    public func onExitCommand(perform action: (() -> Void)?) -> some View {
        modifier(_MOSExitCommandModifier(action: action))
    }
}

/// Um handler de comando de saída registrado enquanto a view está na tela.
final class _MOSExitCommandHandler {
    var action: (() -> Void)?
}

struct _MOSExitCommandModifier: ViewModifier {
    var action: (() -> Void)?
    @State private var handler = _MOSExitCommandHandler()

    func body(content: Content) -> some View {
        let handler = handler
        handler.action = action
        return content
            .onAppear { MOSCommandInput.push(handler) }
            .onDisappear { MOSCommandInput.remove(handler) }
    }
}

/// Os comandos de saída das views na tela, do mais antigo ao mais recente.
enum MOSCommandInput {
    nonisolated(unsafe) private static var exitHandlers: [_MOSExitCommandHandler] = []

    static func push(_ handler: _MOSExitCommandHandler) {
        exitHandlers.removeAll { $0 === handler }
        exitHandlers.append(handler)
    }

    static func remove(_ handler: _MOSExitCommandHandler) {
        exitHandlers.removeAll { $0 === handler }
    }

    /// Esc: roda o comando de saída mais recente que tem ação; devolve se algum tratou.
    static func exitCommand() -> Bool {
        for handler in exitHandlers.reversed() {
            if let action = handler.action {
                action()
                return true
            }
        }
        return false
    }
}
