// mOS — lote 40 do SwiftUI (Core): efeitos primitivos do SwiftUICore do SDK que o Core do mOS ainda não tinha, com os
// nomes e o leiaute do x86_64-apple-macos.swiftinterface do SwiftUICore. Os dois montam o grafo pelo de um modificador
// auxiliar do mOS (modifier[\._mosAux]), como os modificadores do Grid.
//  - _LayoutDirectionBehaviorEffect (layoutDirectionBehavior(_:)): .fixed põe o conteúdo da esquerda para a direita;
//    .mirrors(in:) espelha o conteúdo na horizontal quando a direção do ambiente é a dada.
//  - _ScrollClipEffect: recorta o conteúdo pela forma (o _ClipEffect).
public import Foundation
public import CoreGraphics

// MARK: - Comportamento na direção do layout

@available(macOS 14.0, *)
@frozen nonisolated public struct _LayoutDirectionBehaviorEffect: ViewModifier {
    public var behavior: LayoutDirectionBehavior

    @inlinable nonisolated public init(behavior: LayoutDirectionBehavior) {
        self.behavior = behavior
    }

    var _mosAux: _MOSLayoutDirectionBehavior { _MOSLayoutDirectionBehavior(behavior: behavior) }

    public static func _makeView(modifier: _GraphValue<_LayoutDirectionBehaviorEffect>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _MOSLayoutDirectionBehavior._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public static func _makeViewList(modifier: _GraphValue<_LayoutDirectionBehaviorEffect>, inputs: _ViewListInputs,
                                     body: @escaping (_Graph, _ViewListInputs) -> _ViewListOutputs) -> _ViewListOutputs {
        _MOSLayoutDirectionBehavior._makeViewList(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public typealias Body = Never
}

@available(macOS 14.0, *)
extension _LayoutDirectionBehaviorEffect: Sendable {}

/// O corpo do _LayoutDirectionBehaviorEffect: lê a direção do ambiente e decide.
struct _MOSLayoutDirectionBehavior: ViewModifier {
    let behavior: LayoutDirectionBehavior
    @Environment(\.layoutDirection) private var direcao

    func body(content: Content) -> some View {
        let espelha = behavior.shouldFlip(in: direcao)
        content
            .environment(\.layoutDirection, behavior == .fixed ? .leftToRight : direcao)
            .scaleEffect(x: espelha ? -1 : 1, y: 1)
    }
}

// MARK: - Recorte da rolagem

@available(macOS 15.0, *)
@frozen nonisolated public struct _ScrollClipEffect<ClipShape>: ViewModifier, Animatable where ClipShape: Shape {
    public var shape: ClipShape

    @inlinable nonisolated public init(shape: ClipShape) {
        self.shape = shape
    }

    nonisolated public var animatableData: ClipShape.AnimatableData {
        get { shape.animatableData }
        set { shape.animatableData = newValue }
    }

    var _mosAux: _ClipEffect<ClipShape> { _ClipEffect(shape: shape) }

    public static func _makeView(modifier: _GraphValue<_ScrollClipEffect<ClipShape>>, inputs: _ViewInputs,
                                 body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs) -> _ViewOutputs {
        _ClipEffect<ClipShape>._makeView(modifier: modifier[\._mosAux], inputs: inputs, body: body)
    }

    public typealias AnimatableData = ClipShape.AnimatableData
    public typealias Body = Never
}

@available(macOS 15.0, *)
extension _ScrollClipEffect: Sendable {}
