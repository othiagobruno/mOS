public import Foundation
public import CoreText

// MARK: - Prominence

/// O destaque de um elemento (cabeçalho de seção, controle): padrão ou aumentado.
@available(macOS 12.0, *)
public enum Prominence: Hashable, Sendable {
    case standard
    case increased
}

private struct _MOSHeaderProminenceKey: EnvironmentKey {
    static var defaultValue: Prominence { .standard }
}

extension EnvironmentValues {
    @available(macOS 12.0, *)
    public var headerProminence: Prominence {
        get { self[_MOSHeaderProminenceKey.self] }
        set { self[_MOSHeaderProminenceKey.self] = newValue }
    }
}

// O código inline do SDK lê a mesma chave que appearsActive.
extension EnvironmentValues {
    @usableFromInline
    internal var _appearsActive: Bool {
        get { appearsActive }
        set { appearsActive = newValue }
    }
}

@available(macOS 26.0, *)
private struct MOSLineHeightKey: EnvironmentKey {
    static var defaultValue: AttributedString.LineHeight? { nil }
}

extension EnvironmentValues {
    @available(macOS 26.0, *)
    public var lineHeight: AttributedString.LineHeight? {
        get { self[MOSLineHeightKey.self] }
        set { self[MOSLineHeightKey.self] = newValue }
    }
}
