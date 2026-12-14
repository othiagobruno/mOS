// mOS — modificadores do SwiftUICore da Apple que o upstream OpenSwiftUI não tem e que os apps embutem por @inlinable
// (o app monta o struct @frozen e chama modifier(_:), então o layout dos campos segue o da Apple):
//
// - _FlipForRTLEffect / flipsForRightToLeftLayoutDirection(_:): espelha a view quando o ambiente é da direita para a
//   esquerda e o efeito está ligado.
// - EnvironmentValues.textContentType (String?, o NSTextContentType do macOS): só guarda o valor.
// O _AnchorWritingModifier/anchorPreference fica em MOSPreferenceReading.swift e o _ColorMultiplyEffect/colorMultiply
// em MOSColorEffects.swift.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
package import OpenAttributeGraphShims
public import Foundation

// MARK: - _FlipForRTLEffect

@available(macOS 10.15, *)
@frozen
public struct _FlipForRTLEffect: ViewModifier, Equatable {
    public var isEnabled: Bool

    @inlinable
    public init(isEnabled: Bool) {
        self.isEnabled = isEnabled
    }

    public static func == (a: _FlipForRTLEffect, b: _FlipForRTLEffect) -> Bool { a.isEnabled == b.isEnabled }

    public func body(content: Content) -> some View {
        _MOSFlipForRTL(content: content, isEnabled: isEnabled)
    }
}

private struct _MOSFlipForRTL<C: View>: View {
    var content: C
    var isEnabled: Bool
    @Environment(\.layoutDirection) private var direction

    var body: some View {
        content.scaleEffect(x: isEnabled && direction == .rightToLeft ? -1 : 1, y: 1)
    }
}

@available(macOS 10.15, *)
extension View {
    /// Espelha a view na horizontal quando o layout é da direita para a esquerda.
    @inlinable
    public func flipsForRightToLeftLayoutDirection(_ enabled: Bool) -> some View {
        modifier(_FlipForRTLEffect(isEnabled: enabled))
    }
}

// MARK: - textContentType

private struct MOSTextContentTypeKey: EnvironmentKey {
    static var defaultValue: String? { nil }
}

@available(macOS 11.0, *)
extension EnvironmentValues {
    /// O tipo de conteúdo dos campos de texto (o NSTextContentType do macOS). O mOS só guarda o valor.
    public var textContentType: String? {
        get { self[MOSTextContentTypeKey.self] }
        set { self[MOSTextContentTypeKey.self] = newValue }
    }
}
// MARK: - Animation.spring(_:blendDuration:)

@available(macOS 14.0, *)
extension Animation {
    /// Uma animação de mola a partir de um Spring (resposta e amortecimento dele).
    public static func spring(_ spring: Spring, blendDuration: TimeInterval = 0.0) -> Animation {
        .spring(response: spring.response, dampingFraction: spring.dampingRatio, blendDuration: blendDuration)
    }
}

// MARK: - MenuOrder e valores de ambiente de listas, menus e busca

@available(macOS 13.0, *)
public struct MenuOrder: Equatable, Hashable, Sendable {
    enum Kind: Hashable { case automatic, priority, fixed }
    var kind: Kind
    public static let automatic = MenuOrder(kind: .automatic)
    @available(macOS, unavailable)
    public static let priority = MenuOrder(kind: .priority)
    public static let fixed = MenuOrder(kind: .fixed)
}

private struct MOSMenuOrderKey: EnvironmentKey {
    static var defaultValue: MenuOrder { .automatic }
}

private struct MOSDefaultMinListHeaderHeightKey: EnvironmentKey {
    static var defaultValue: CGFloat? { nil }
}

package struct _MOSIsSearchingKey: EnvironmentKey {
    package static var defaultValue: Bool { false }
}

extension EnvironmentValues {
    /// A ordem dos itens dos menus (o mOS sempre desenha na ordem do código, que é a do .fixed no macOS).
    @available(macOS 13.0, *)
    public var menuOrder: MenuOrder {
        get { self[MOSMenuOrderKey.self] }
        set { self[MOSMenuOrderKey.self] = newValue }
    }

    /// A altura mínima dos cabeçalhos de seção das listas (nil: a do sistema).
    @available(macOS 10.15, *)
    public var defaultMinListHeaderHeight: CGFloat? {
        get { self[MOSDefaultMinListHeaderHeightKey.self] }
        set { self[MOSDefaultMinListHeaderHeightKey.self] = newValue }
    }

    /// Se uma busca (searchable) está ativa acima da view. No mOS vale true enquanto o campo de busca tem texto (não há
    /// foco de campo de busca separado do texto).
    @available(macOS 12.0, *)
    public var isSearching: Bool { self[_MOSIsSearchingKey.self] }
}

#endif
