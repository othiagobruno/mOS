// mOS — ContentTransition.symbolEffect(_:options:) no módulo do core. O upstream declara no módulo de UI, e um membro
// de tipo do core declarado lá ganha contexto de extensão no nome mangled (…VAAE…) e não casa com o da Apple
// ($s7SwiftUI17ContentTransitionV12symbolEffect_7options…). A conversão do efeito é a mesma do SymbolEffectAPI.swift.
#if OPENSWIFTUI_LINK_SYMBOLS
@_spi(Private) public import Symbols
import OpenRenderBoxShims

@available(OpenSwiftUI_v5_0, *)
extension ContentTransition {
    /// Transição de conteúdo que aplica a animação Replace às imagens de símbolo.
    public static func symbolEffect<T>(
        _ effect: T,
        options: SymbolEffectOptions = .default
    ) -> ContentTransition where T: ContentTransitionSymbolEffect, T: Symbols.SymbolEffect {
        guard let config = _mosReplaceConfiguration(effect.configuration, options: options) else {
            return .default
        }
        return ContentTransition(storage: .symbolReplace(config))
    }

    @_alwaysEmitIntoClient
    public static var symbolEffect: ContentTransition {
        symbolEffect(.automatic)
    }
}

private func _mosReplaceConfiguration(_ config: SymbolEffectConfiguration,
                                      options: SymbolEffectOptions) -> _SymbolEffect.ReplaceConfiguration? {
    func replace(_ effect: ReplaceSymbolEffect, allowMagic: Bool) -> _SymbolEffect.ReplaceConfiguration {
        var c = _SymbolEffect.ReplaceConfiguration()
        c.layered = effect.isLayered ?? true
        c.speed = Float(options.speed)
        switch effect.style {
        case .downUp: c.flags.insert(.down)
        case .upUp: c.flags.insert(.up)
        case .offUp: c.flags.insert(.offUp)
        default: break
        }
        if !allowMagic {
            c.flags.insert(.noSlashes)
            c.flags.insert(.noBadges)
        }
        return c
    }
    switch config.effect {
    case let .replace(effect):
        return replace(effect, allowMagic: effect.style == nil && isLinkedOnOrAfter(.v6))
    case .automatic:
        var c = _SymbolEffect.ReplaceConfiguration()
        c.speed = Float(options.speed)
        return c
    case let .magicReplace(effect):
        return replace(effect.fallback, allowMagic: true)
    default:
        return nil
    }
}
#endif
