// Destaque do selo das linhas (BadgeProminence) e a chave de ambiente. Mora no core porque o membro de
// EnvironmentValues declarado no módulo de UI ganha contexto de extensão no nome mangled.
public import Foundation

/// Quanto destaque o selo de uma linha recebe.
@available(macOS 14.0, *)
public struct BadgeProminence: Hashable, Sendable {
    let nivel: Int
    public static let decreased = BadgeProminence(nivel: -1)
    public static let standard = BadgeProminence(nivel: 0)
    public static let increased = BadgeProminence(nivel: 1)
}

private struct _MOSBadgeProminenceKey: EnvironmentKey {
    static var defaultValue: BadgeProminence { .standard }
}

@available(macOS 14.0, *)
extension EnvironmentValues {
    public var badgeProminence: BadgeProminence {
        get { self[_MOSBadgeProminenceKey.self] }
        set { self[_MOSBadgeProminenceKey.self] = newValue }
    }
}

@available(macOS 14.0, *)
extension View {
    @inlinable nonisolated public func badgeProminence(_ prominence: BadgeProminence) -> some View {
        environment(\.badgeProminence, prominence)
    }
}

/// Nível do destaque (o desenho do selo fica no módulo de UI).
@available(macOS 14.0, *)
extension BadgeProminence {
    package var _mosNivel: Int { nivel }
}
