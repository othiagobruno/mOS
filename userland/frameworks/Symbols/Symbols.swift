// mOS — Symbols: a API Swift dos efeitos de símbolo (SymbolEffect e os efeitos prontos, SymbolEffectOptions), com os
// nomes e o ABI do Symbols.framework do macOS (Symbols.swiftinterface do SDK). O SwiftUI (OpenSwiftUI, com
// OPENSWIFTUI_LINK_SYMBOLS) lê cada efeito pelo SPI "Private" abaixo (`configuration.effect`, `isLayered`, `isUp`...)
// e o transforma no _SymbolEffect que anima a imagem. As classes ObjC (NSSymbolEffect...) continuam no libSystem.mos.

// MARK: - SymbolEffect

public protocol SymbolEffect: Hashable, Sendable {
    var configuration: SymbolEffectConfiguration { get }
}

/// O efeito, sem o tipo: o que o SwiftUI guarda nos modificadores (`_IndefiniteSymbolEffectModifier.config`).
public struct SymbolEffectConfiguration: Hashable, Sendable {
    @_spi(Private)
    public enum Effect: Hashable, Sendable {
        case pulse(PulseSymbolEffect)
        case bounce(BounceSymbolEffect)
        case variableColor(VariableColorSymbolEffect)
        case scale(ScaleSymbolEffect)
        case appear(AppearSymbolEffect)
        case disappear(DisappearSymbolEffect)
        case replace(ReplaceSymbolEffect)
        case magicReplace(MagicReplaceSymbolEffect)
        case automatic(AutomaticSymbolEffect)
        case wiggle(WiggleSymbolEffect)
        case rotate(RotateSymbolEffect)
        case breathe(BreatheSymbolEffect)
        case drawOn(DrawOnSymbolEffect)
        case drawOff(DrawOffSymbolEffect)
    }

    @_spi(Private)
    public var effect: Effect

    @_spi(Private)
    public init(effect: Effect) {
        self.effect = effect
    }
}

// MARK: - Pulse

extension SymbolEffect where Self == PulseSymbolEffect {
    @_alwaysEmitIntoClient public static var pulse: PulseSymbolEffect {
        PulseSymbolEffect()
    }
}

public struct PulseSymbolEffect: SymbolEffect {
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var byLayer: PulseSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: PulseSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .pulse(self)) }
}

// MARK: - Bounce

extension SymbolEffect where Self == BounceSymbolEffect {
    @_alwaysEmitIntoClient public static var bounce: BounceSymbolEffect {
        BounceSymbolEffect()
    }
}

public struct BounceSymbolEffect: SymbolEffect {
    @_spi(Private) public var isUp: Bool?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var up: BounceSymbolEffect { var e = self; e.isUp = true; return e }
    public var down: BounceSymbolEffect { var e = self; e.isUp = false; return e }
    public var byLayer: BounceSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: BounceSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .bounce(self)) }
}

// MARK: - Variable color

extension SymbolEffect where Self == VariableColorSymbolEffect {
    @_alwaysEmitIntoClient public static var variableColor: VariableColorSymbolEffect {
        VariableColorSymbolEffect()
    }
}

public struct VariableColorSymbolEffect: SymbolEffect {
    @_spi(Private) public var isReversing: Bool?
    @_spi(Private) public var isIterative: Bool?
    /// `hideInactiveLayers` (true) ou `dimInactiveLayers` (false)
    @_spi(Private) public var hasReveal: Bool?

    @usableFromInline
    internal init() {}

    public var reversing: VariableColorSymbolEffect { var e = self; e.isReversing = true; return e }
    public var nonReversing: VariableColorSymbolEffect { var e = self; e.isReversing = false; return e }
    public var cumulative: VariableColorSymbolEffect { var e = self; e.isIterative = false; return e }
    public var iterative: VariableColorSymbolEffect { var e = self; e.isIterative = true; return e }
    public var hideInactiveLayers: VariableColorSymbolEffect { var e = self; e.hasReveal = true; return e }
    public var dimInactiveLayers: VariableColorSymbolEffect { var e = self; e.hasReveal = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .variableColor(self)) }
}

// MARK: - Scale

extension SymbolEffect where Self == ScaleSymbolEffect {
    @_alwaysEmitIntoClient public static var scale: ScaleSymbolEffect {
        ScaleSymbolEffect()
    }
}

public struct ScaleSymbolEffect: SymbolEffect {
    @_spi(Private) public var isUp: Bool?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var up: ScaleSymbolEffect { var e = self; e.isUp = true; return e }
    public var down: ScaleSymbolEffect { var e = self; e.isUp = false; return e }
    public var byLayer: ScaleSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: ScaleSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .scale(self)) }
}

// MARK: - Appear / Disappear

extension SymbolEffect where Self == AppearSymbolEffect {
    @_alwaysEmitIntoClient public static var appear: AppearSymbolEffect {
        AppearSymbolEffect()
    }
}

public struct AppearSymbolEffect: SymbolEffect {
    @_spi(Private) public var isUp: Bool?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var up: AppearSymbolEffect { var e = self; e.isUp = true; return e }
    public var down: AppearSymbolEffect { var e = self; e.isUp = false; return e }
    public var byLayer: AppearSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: AppearSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .appear(self)) }
}

extension SymbolEffect where Self == DisappearSymbolEffect {
    @_alwaysEmitIntoClient public static var disappear: DisappearSymbolEffect {
        DisappearSymbolEffect()
    }
}

public struct DisappearSymbolEffect: SymbolEffect {
    @_spi(Private) public var isUp: Bool?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var up: DisappearSymbolEffect { var e = self; e.isUp = true; return e }
    public var down: DisappearSymbolEffect { var e = self; e.isUp = false; return e }
    public var byLayer: DisappearSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: DisappearSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .disappear(self)) }
}

// MARK: - Replace

extension SymbolEffect where Self == ReplaceSymbolEffect {
    @_alwaysEmitIntoClient public static var replace: ReplaceSymbolEffect {
        ReplaceSymbolEffect()
    }
}

public struct ReplaceSymbolEffect: SymbolEffect {
    @_spi(Private)
    public enum ReplaceStyle: Hashable, Sendable {
        case downUp
        case upUp
        case offUp
    }

    @_spi(Private) public var style: ReplaceStyle?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var downUp: ReplaceSymbolEffect { var e = self; e.style = .downUp; return e }
    public var upUp: ReplaceSymbolEffect { var e = self; e.style = .upUp; return e }
    public var offUp: ReplaceSymbolEffect { var e = self; e.style = .offUp; return e }
    public var byLayer: ReplaceSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: ReplaceSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .replace(self)) }
}

extension ReplaceSymbolEffect {
    /// A troca "mágica" (o desenho comum aos dois símbolos fica, o resto troca); `fallback` quando não há o que casar.
    public struct MagicReplace: SymbolEffect {
        @_spi(Private) public var fallback: ReplaceSymbolEffect

        init(fallback: ReplaceSymbolEffect) {
            self.fallback = fallback
        }

        public var configuration: SymbolEffectConfiguration {
            SymbolEffectConfiguration(effect: .magicReplace(MagicReplaceSymbolEffect(fallback: fallback)))
        }
    }

    public func magic(fallback: ReplaceSymbolEffect) -> ReplaceSymbolEffect.MagicReplace {
        MagicReplace(fallback: fallback)
    }

    /// a forma anterior (macOS 15) do mesmo efeito, com o tipo MagicReplaceSymbolEffect
    public func magic(fallback: ReplaceSymbolEffect) -> MagicReplaceSymbolEffect {
        MagicReplaceSymbolEffect(fallback: fallback)
    }

    public static var downUp: ReplaceSymbolEffect { ReplaceSymbolEffect().downUp }
    public static var upUp: ReplaceSymbolEffect { ReplaceSymbolEffect().upUp }
    public static var offUp: ReplaceSymbolEffect { ReplaceSymbolEffect().offUp }
}

/// A troca mágica com o tipo do macOS 15 (antes de ReplaceSymbolEffect.MagicReplace).
public struct MagicReplaceSymbolEffect: SymbolEffect {
    @_spi(Private) public var fallback: ReplaceSymbolEffect

    init(fallback: ReplaceSymbolEffect) {
        self.fallback = fallback
    }

    @_spi(Private) public static var replace: ReplaceSymbolEffect { ReplaceSymbolEffect() }

    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .magicReplace(self)) }
}

extension MagicReplaceSymbolEffect: ContentTransitionSymbolEffect {}

// MARK: - Automatic

extension SymbolEffect where Self == AutomaticSymbolEffect {
    @_alwaysEmitIntoClient public static var automatic: AutomaticSymbolEffect {
        AutomaticSymbolEffect()
    }
}

public struct AutomaticSymbolEffect: SymbolEffect {
    @usableFromInline
    internal init() {}

    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .automatic(self)) }
}

// MARK: - Wiggle

extension SymbolEffect where Self == WiggleSymbolEffect {
    @_alwaysEmitIntoClient public static var wiggle: WiggleSymbolEffect {
        WiggleSymbolEffect()
    }
}

public struct WiggleSymbolEffect: SymbolEffect {
    @_spi(Private)
    public enum WiggleStyle: Hashable, Sendable {
        /// horário (true) ou anti-horário (false)
        case rotational(Bool)
        /// direção fixa, em graus (0 = direita, 90 = cima)
        case linear(Double)
        /// para a frente (true) ou para trás (false) no sentido da escrita
        case localized(Bool)
    }

    @_spi(Private) public var style: WiggleStyle?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    private func with(_ s: WiggleStyle) -> WiggleSymbolEffect { var e = self; e.style = s; return e }

    public var clockwise: WiggleSymbolEffect { with(.rotational(true)) }
    public var counterClockwise: WiggleSymbolEffect { with(.rotational(false)) }
    public var left: WiggleSymbolEffect { with(.linear(180)) }
    public var right: WiggleSymbolEffect { with(.linear(0)) }
    public var up: WiggleSymbolEffect { with(.linear(90)) }
    public var down: WiggleSymbolEffect { with(.linear(270)) }
    public var forward: WiggleSymbolEffect { with(.localized(true)) }
    public var backward: WiggleSymbolEffect { with(.localized(false)) }
    public func custom(angle: Double) -> WiggleSymbolEffect { with(.linear(angle)) }
    public var byLayer: WiggleSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: WiggleSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .wiggle(self)) }
}

// MARK: - Rotate

extension SymbolEffect where Self == RotateSymbolEffect {
    @_alwaysEmitIntoClient public static var rotate: RotateSymbolEffect {
        RotateSymbolEffect()
    }
}

public struct RotateSymbolEffect: SymbolEffect {
    @_spi(Private) public var isClockwise: Bool?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var clockwise: RotateSymbolEffect { var e = self; e.isClockwise = true; return e }
    public var counterClockwise: RotateSymbolEffect { var e = self; e.isClockwise = false; return e }
    public var byLayer: RotateSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: RotateSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .rotate(self)) }
}

// MARK: - Breathe

extension SymbolEffect where Self == BreatheSymbolEffect {
    @_alwaysEmitIntoClient public static var breathe: BreatheSymbolEffect {
        BreatheSymbolEffect()
    }
}

public struct BreatheSymbolEffect: SymbolEffect {
    @_spi(Private)
    public enum BreatheStyle: Hashable, Sendable {
        /// escala e opacidade ("pulse")
        case dim
        /// só escala ("plain")
        case scale
    }

    @_spi(Private) public var style: BreatheStyle?
    @_spi(Private) public var isLayered: Bool?

    @usableFromInline
    internal init() {}

    public var pulse: BreatheSymbolEffect { var e = self; e.style = .dim; return e }
    public var plain: BreatheSymbolEffect { var e = self; e.style = .scale; return e }
    /// os nomes do macOS 15 para `pulse` e `plain`
    @_spi(Private) public var dim: BreatheSymbolEffect { pulse }
    @_spi(Private) public var scale: BreatheSymbolEffect { plain }
    public var byLayer: BreatheSymbolEffect { var e = self; e.isLayered = true; return e }
    public var wholeSymbol: BreatheSymbolEffect { var e = self; e.isLayered = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .breathe(self)) }
}

// MARK: - Draw on / Draw off

/// Como o desenho percorre o símbolo: camada por camada, o símbolo inteiro ou cada camada por si.
@_spi(Private)
public enum DrawLayerBehavior: Hashable, Sendable {
    case byLayer
    case wholeSymbol
    case individually
}

extension SymbolEffect where Self == DrawOnSymbolEffect {
    @_alwaysEmitIntoClient public static var drawOn: DrawOnSymbolEffect {
        DrawOnSymbolEffect()
    }
}

public struct DrawOnSymbolEffect: SymbolEffect {
    @_spi(Private) public var layerBehavior: DrawLayerBehavior?

    @usableFromInline
    internal init() {}

    public var byLayer: DrawOnSymbolEffect { var e = self; e.layerBehavior = .byLayer; return e }
    public var wholeSymbol: DrawOnSymbolEffect { var e = self; e.layerBehavior = .wholeSymbol; return e }
    public var individually: DrawOnSymbolEffect { var e = self; e.layerBehavior = .individually; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .drawOn(self)) }
}

extension SymbolEffect where Self == DrawOffSymbolEffect {
    @_alwaysEmitIntoClient public static var drawOff: DrawOffSymbolEffect {
        DrawOffSymbolEffect()
    }
}

public struct DrawOffSymbolEffect: SymbolEffect {
    @_spi(Private) public var layerBehavior: DrawLayerBehavior?
    @_spi(Private) public var isReversed: Bool?

    @usableFromInline
    internal init() {}

    public var byLayer: DrawOffSymbolEffect { var e = self; e.layerBehavior = .byLayer; return e }
    public var wholeSymbol: DrawOffSymbolEffect { var e = self; e.layerBehavior = .wholeSymbol; return e }
    public var individually: DrawOffSymbolEffect { var e = self; e.layerBehavior = .individually; return e }
    public var reversed: DrawOffSymbolEffect { var e = self; e.isReversed = true; return e }
    public var nonReversed: DrawOffSymbolEffect { var e = self; e.isReversed = false; return e }
    public var configuration: SymbolEffectConfiguration { SymbolEffectConfiguration(effect: .drawOff(self)) }
}

// MARK: - SymbolEffectOptions

public struct SymbolEffectOptions: Hashable, Sendable {
    @_spi(Private)
    public enum RepeatOption: Hashable, Sendable {
        case count(Int)
        case indefinite
    }

    /// multiplicador da velocidade (1 = a do sistema)
    @_spi(Private) public var speed: Double = 1
    /// nil: o padrão do efeito (o SwiftUI decide se repete)
    @_spi(Private) public var `repeat`: RepeatOption?
    /// pausa entre as repetições, em segundos
    @_spi(Private) public var repeatDelay: Double?
    /// repetição contínua (sem voltar ao repouso entre as voltas)
    @_spi(Private) public var prefersContinuous: Bool = false

    init() {}

    public static var `default`: SymbolEffectOptions { SymbolEffectOptions() }

    public static func speed(_ speed: Double) -> SymbolEffectOptions { SymbolEffectOptions().speed(speed) }
    public func speed(_ speed: Double) -> SymbolEffectOptions { var o = self; o.speed = speed; return o }

    /// `nil` repete sem fim; um número repete aquela quantidade de vezes
    public static func `repeat`(_ count: Int?) -> SymbolEffectOptions { SymbolEffectOptions().repeat(count) }
    public func `repeat`(_ count: Int?) -> SymbolEffectOptions {
        var o = self
        o.repeat = count.map { .count(max($0, 0)) } ?? .indefinite
        o.prefersContinuous = false
        return o
    }

    public static var repeating: SymbolEffectOptions { SymbolEffectOptions().repeating }
    public var repeating: SymbolEffectOptions { self.repeat(nil as Int?) }
    public static var nonRepeating: SymbolEffectOptions { SymbolEffectOptions().nonRepeating }
    public var nonRepeating: SymbolEffectOptions { self.repeat(1 as Int?) }
}

extension SymbolEffectOptions {
    public struct RepeatBehavior {
        var count: Int?
        var delay: Double?
        var continuous: Bool

        init(count: Int?, delay: Double?, continuous: Bool) {
            self.count = count
            self.delay = delay
            self.continuous = continuous
        }

        public static var periodic: SymbolEffectOptions.RepeatBehavior {
            RepeatBehavior(count: nil, delay: nil, continuous: false)
        }

        public static func periodic(_ count: Int? = nil, delay: Double? = nil) -> SymbolEffectOptions.RepeatBehavior {
            RepeatBehavior(count: count, delay: delay, continuous: false)
        }

        public static var continuous: SymbolEffectOptions.RepeatBehavior {
            RepeatBehavior(count: nil, delay: nil, continuous: true)
        }
    }

    public func `repeat`(_ behavior: SymbolEffectOptions.RepeatBehavior) -> SymbolEffectOptions {
        var o = self
        o.repeat = behavior.count.map { .count(max($0, 0)) } ?? .indefinite
        o.repeatDelay = behavior.delay
        o.prefersContinuous = behavior.continuous
        return o
    }

    public static func `repeat`(_ behavior: SymbolEffectOptions.RepeatBehavior) -> SymbolEffectOptions {
        SymbolEffectOptions().repeat(behavior)
    }
}

// MARK: - SymbolEffectOptions: as formas do macOS 14/15 (o binário de um app antigo ainda as chama)

extension SymbolEffectOptions {
    @_spi(Private)
    public struct _RepeatStyle {
        var behavior: RepeatBehavior

        public static var periodic: SymbolEffectOptions._RepeatStyle { _RepeatStyle(behavior: .periodic) }
        public static func periodic(_ count: Int? = nil, delay: Double? = nil) -> SymbolEffectOptions._RepeatStyle {
            _RepeatStyle(behavior: .periodic(count, delay: delay))
        }
        public static var continuous: SymbolEffectOptions._RepeatStyle { _RepeatStyle(behavior: .continuous) }
    }

    @_spi(Private)
    public func _repeat(_ style: SymbolEffectOptions._RepeatStyle) -> SymbolEffectOptions { self.repeat(style.behavior) }
    @_spi(Private)
    public static func _repeat(_ style: SymbolEffectOptions._RepeatStyle) -> SymbolEffectOptions {
        SymbolEffectOptions().repeat(style.behavior)
    }

    @_spi(Private)
    public func `repeat`(_ count: Int?, delay: Double) -> SymbolEffectOptions {
        self.repeat(.periodic(count, delay: delay))
    }
    @_spi(Private)
    public static func `repeat`(_ count: Int?, delay: Double) -> SymbolEffectOptions {
        SymbolEffectOptions().repeat(count, delay: delay)
    }

    @_spi(Private)
    public func repeating(delay: Double) -> SymbolEffectOptions { self.repeat(nil, delay: delay) }
    @_spi(Private)
    public static func repeating(delay: Double) -> SymbolEffectOptions { SymbolEffectOptions().repeating(delay: delay) }
}

// MARK: - Protocolos marcadores (que efeito serve para quê)

@_marker public protocol TransitionSymbolEffect {}
extension AppearSymbolEffect: TransitionSymbolEffect {}
extension DisappearSymbolEffect: TransitionSymbolEffect {}
extension AutomaticSymbolEffect: TransitionSymbolEffect {}
extension DrawOnSymbolEffect: TransitionSymbolEffect {}
extension DrawOffSymbolEffect: TransitionSymbolEffect {}

@_marker public protocol ContentTransitionSymbolEffect {}
extension ReplaceSymbolEffect: ContentTransitionSymbolEffect {}
extension AutomaticSymbolEffect: ContentTransitionSymbolEffect {}
extension ReplaceSymbolEffect.MagicReplace: ContentTransitionSymbolEffect {}

@_marker public protocol IndefiniteSymbolEffect {}
extension PulseSymbolEffect: IndefiniteSymbolEffect {}
extension VariableColorSymbolEffect: IndefiniteSymbolEffect {}
extension ScaleSymbolEffect: IndefiniteSymbolEffect {}
extension AppearSymbolEffect: IndefiniteSymbolEffect {}
extension DisappearSymbolEffect: IndefiniteSymbolEffect {}
extension WiggleSymbolEffect: IndefiniteSymbolEffect {}
extension RotateSymbolEffect: IndefiniteSymbolEffect {}
extension BreatheSymbolEffect: IndefiniteSymbolEffect {}
extension BounceSymbolEffect: IndefiniteSymbolEffect {}
extension DrawOnSymbolEffect: IndefiniteSymbolEffect {}
extension DrawOffSymbolEffect: IndefiniteSymbolEffect {}

@_marker public protocol DiscreteSymbolEffect {}
extension BounceSymbolEffect: DiscreteSymbolEffect {}
extension PulseSymbolEffect: DiscreteSymbolEffect {}
extension VariableColorSymbolEffect: DiscreteSymbolEffect {}
extension WiggleSymbolEffect: DiscreteSymbolEffect {}
extension RotateSymbolEffect: DiscreteSymbolEffect {}
extension BreatheSymbolEffect: DiscreteSymbolEffect {}
