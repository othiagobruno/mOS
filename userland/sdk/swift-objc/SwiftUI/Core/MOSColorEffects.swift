// mOS — efeitos de cor do SwiftUICore que o OpenSwiftUI ainda não tem: inversão, luminância para alfa, matriz de
// cor, multiplicação, monocromático, limiar de alfa e o grupo de composição condicional. Mesma forma do SDK (macOS 26,
// SwiftUICore.swiftinterface): structs @frozen, o RendererEffect para os que não dependem do ambiente e o
// EnvironmentalModifier com um `_Resolved` para os que resolvem uma Color. Cada um vira um filtro da lista de exibição
// (GraphicsFilter), que o renderizador do mOS já desenha (OpenSwiftUIMOS/Core/MOSDisplayListRenderer.swift).
package import Foundation
package import MOSFoundationExtras

// MARK: - _ColorInvertEffect

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _ColorInvertEffect: RendererEffect, Equatable {
    @inlinable
    nonisolated public init() {}

    package func effectValue(size: CGSize) -> DisplayList.Effect {
        .filter(.colorInvert)
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = Never
}

@available(*, unavailable)
extension _ColorInvertEffect: Sendable {}

@available(OpenSwiftUI_v1_0, *)
extension View {
    /// Inverte as cores da view (cada componente vira 1 − valor; o alfa fica).
    @inlinable
    nonisolated public func colorInvert() -> some View {
        modifier(_ColorInvertEffect())
    }
}

// MARK: - _LuminanceToAlphaEffect

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _LuminanceToAlphaEffect: RendererEffect, Equatable {
    @inlinable
    nonisolated public init() {}

    package func effectValue(size: CGSize) -> DisplayList.Effect {
        .filter(.luminanceToAlpha)
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = Never
}

@available(*, unavailable)
extension _LuminanceToAlphaEffect: Sendable {}

@available(OpenSwiftUI_v1_0, *)
extension View {
    /// Usa a luminância de cada pixel como alfa de uma máscara: regiões escuras ficam transparentes e claras ficam
    /// opacas (pretas).
    @inlinable
    nonisolated public func luminanceToAlpha() -> some View {
        modifier(_LuminanceToAlphaEffect())
    }
}

// MARK: - _ColorMatrixEffect

@available(OpenSwiftUI_v2_0, *)
@frozen
public struct _ColorMatrixEffect: RendererEffect {
    public var matrix: _ColorMatrix

    @inlinable
    public init(matrix: _ColorMatrix) {
        self.matrix = matrix
    }

    package func effectValue(size: CGSize) -> DisplayList.Effect {
        .filter(.colorMatrix(matrix, premultiplied: false))
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = Never
}

@available(*, unavailable)
extension _ColorMatrixEffect: Sendable {}

@available(OpenSwiftUI_v2_0, *)
extension View {
    /// Aplica uma matriz de cor 4×5 (RGBA mais deslocamento) ao conteúdo, com as cores não pré-multiplicadas.
    nonisolated public func _colorMatrix(_ matrix: _ColorMatrix) -> some View {
        modifier(_ColorMatrixEffect(matrix: matrix))
    }
}

/// A mesma matriz aplicada às cores pré-multiplicadas pelo alfa.
@frozen
public struct _PremultipliedColorMatrixEffect: RendererEffect {
    public var matrix: _ColorMatrix

    public init(matrix: _ColorMatrix) {
        self.matrix = matrix
    }

    package func effectValue(size: CGSize) -> DisplayList.Effect {
        .filter(.colorMatrix(matrix, premultiplied: true))
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = Never
}

// MARK: - _ColorMultiplyEffect

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _ColorMultiplyEffect: EnvironmentalModifier, Equatable {
    public var color: Color

    @inlinable
    nonisolated public init(color: Color) {
        self.color = color
    }

    nonisolated public func resolve(in environment: EnvironmentValues) -> _Resolved {
        _Resolved(color: color.resolve(in: environment))
    }

    @available(OpenSwiftUI_v4_0, *)
    public static var _requiresMainThread: Bool { false }

    @usableFromInline
    internal var _requiresMainThread: Bool { false }

    public struct _Resolved: RendererEffect {
        package var color: Color.Resolved

        package init(color: Color.Resolved) {
            self.color = color
        }

        public typealias AnimatableData = AnimatablePair<Float, AnimatablePair<Float, AnimatablePair<Float, Float>>>

        nonisolated public var animatableData: AnimatableData {
            get { color.animatableData }
            set { color.animatableData = newValue }
        }

        package func effectValue(size: CGSize) -> DisplayList.Effect {
            .filter(.colorMultiply(color))
        }

        public typealias Body = Never
    }

    nonisolated public static func == (a: _ColorMultiplyEffect, b: _ColorMultiplyEffect) -> Bool {
        a.color == b.color
    }

    public typealias Body = Never
    public typealias ResolvedModifier = _Resolved
}

@available(*, unavailable)
extension _ColorMultiplyEffect: Sendable {}

@available(*, unavailable)
extension _ColorMultiplyEffect._Resolved: Sendable {}

@available(OpenSwiftUI_v1_0, *)
extension View {
    /// Multiplica cada pixel da view pela cor dada (componente a componente, alfa incluído).
    @inlinable
    nonisolated public func colorMultiply(_ color: Color) -> some View {
        modifier(_ColorMultiplyEffect(color: color))
    }
}

// MARK: - _ColorMonochromeEffect

@available(OpenSwiftUI_v2_0, *)
@frozen
public struct _ColorMonochromeEffect: EnvironmentalModifier {
    public var color: Color
    public var amount: Double
    public var bias: Double

    @inlinable
    public init(color: Color, amount: Double = 1, bias: Double = 0) {
        self.color = color
        self.bias = bias
        self.amount = amount
    }

    nonisolated public func resolve(in environment: EnvironmentValues) -> _Resolved {
        _Resolved(monochrome: GraphicsFilter.ColorMonochrome(
            color: color.resolve(in: environment),
            amount: Float(amount),
            bias: Float(bias)
        ))
    }

    @available(OpenSwiftUI_v4_0, *)
    public static var _requiresMainThread: Bool { false }

    @usableFromInline
    internal var _requiresMainThread: Bool { false }

    public struct _Resolved: RendererEffect {
        package var monochrome: GraphicsFilter.ColorMonochrome

        package init(monochrome: GraphicsFilter.ColorMonochrome) {
            self.monochrome = monochrome
        }

        // cor (4 componentes), depois a intensidade e o viés
        public typealias AnimatableData = AnimatablePair<Float, AnimatablePair<Float, AnimatablePair<Float, AnimatablePair<Float, AnimatablePair<Float, Float>>>>>

        nonisolated public var animatableData: AnimatableData {
            get {
                let c = monochrome.color.animatableData
                return AnimatablePair(c.first, AnimatablePair(c.second.first, AnimatablePair(c.second.second.first,
                    AnimatablePair(c.second.second.second, AnimatablePair(monochrome.amount, monochrome.bias)))))
            }
            set {
                monochrome.color.animatableData = AnimatablePair(newValue.first, AnimatablePair(newValue.second.first,
                    AnimatablePair(newValue.second.second.first, newValue.second.second.second.first)))
                monochrome.amount = newValue.second.second.second.second.first
                monochrome.bias = newValue.second.second.second.second.second
            }
        }

        package func effectValue(size: CGSize) -> DisplayList.Effect {
            .filter(.colorMonochrome(monochrome))
        }

        public typealias Body = Never
    }

    public typealias Body = Never
    public typealias ResolvedModifier = _Resolved
}

@available(*, unavailable)
extension _ColorMonochromeEffect: Sendable {}

@available(*, unavailable)
extension _ColorMonochromeEffect._Resolved: Sendable {}

@available(OpenSwiftUI_v2_0, *)
extension View {
    /// Pinta a view em tons de uma só cor: `amount` mistura com o original e `bias` desloca a luminância.
    @inlinable
    public func _colorMonochrome(_ color: Color, amount: Double = 1, bias: Double = 0) -> some View {
        modifier(_ColorMonochromeEffect(color: color, amount: amount, bias: bias))
    }
}

// MARK: - _AlphaThresholdEffect

@available(OpenSwiftUI_v6_0, *)
@frozen
public struct _AlphaThresholdEffect: EnvironmentalModifier {
    public var color: Color
    public var amount: Double

    public init(color: Color = .black, amount: Double = 0.5) {
        self.color = color
        self.amount = amount
    }

    nonisolated public func resolve(in environment: EnvironmentValues) -> _Resolved {
        _Resolved(threshold: GraphicsFilter.AlphaThreshold(color: color.resolve(in: environment), amount: Float(amount)))
    }

    nonisolated public static var _requiresMainThread: Bool { false }

    public struct _Resolved: RendererEffect {
        package var threshold: GraphicsFilter.AlphaThreshold

        package init(threshold: GraphicsFilter.AlphaThreshold) {
            self.threshold = threshold
        }

        // cor (4 componentes), depois o limiar
        public typealias AnimatableData = AnimatablePair<Float, AnimatablePair<Float, AnimatablePair<Float, AnimatablePair<Float, Float>>>>

        nonisolated public var animatableData: AnimatableData {
            get {
                let c = threshold.color.animatableData
                return AnimatablePair(c.first, AnimatablePair(c.second.first, AnimatablePair(c.second.second.first,
                    AnimatablePair(c.second.second.second, threshold.amount))))
            }
            set {
                threshold.color.animatableData = AnimatablePair(newValue.first, AnimatablePair(newValue.second.first,
                    AnimatablePair(newValue.second.second.first, newValue.second.second.second.first)))
                threshold.amount = newValue.second.second.second.second
            }
        }

        package func effectValue(size: CGSize) -> DisplayList.Effect {
            .filter(.alphaThreshold(threshold))
        }

        public typealias Body = Never
    }

    public typealias Body = Never
    public typealias ResolvedModifier = _Resolved
}

@available(*, unavailable)
extension _AlphaThresholdEffect: Sendable {}

@available(*, unavailable)
extension _AlphaThresholdEffect._Resolved: Sendable {}

// MARK: - _ConditionalCompositingGroupEffect

/// Grupo de composição que só existe quando `isEnabled` é verdadeiro (sem custo quando desligado).
@frozen
public struct _ConditionalCompositingGroupEffect: RendererEffect, Equatable {
    public var isEnabled: Bool

    nonisolated public init(isEnabled: Bool) {
        self.isEnabled = isEnabled
    }

    package func effectValue(size: CGSize) -> DisplayList.Effect {
        isEnabled ? .compositingGroup : .identity
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = Never
}
