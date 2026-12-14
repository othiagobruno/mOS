// mOS: lote 38 do SwiftUI. As ações de uma seção de container (SectionConfiguration.actions). As seções do mOS não
// guardam ações próprias: a view das ações fica vazia.
public import Foundation


@available(macOS 15.0, *)
extension SectionConfiguration {
    public var actions: SectionConfiguration.Actions { Actions() }

    @MainActor @preconcurrency public struct Actions: View {
        nonisolated init() {}
        @MainActor @preconcurrency public var body: some View { EmptyView() }
    }
}

@available(macOS 15.0, *)
extension SectionConfiguration.Actions: Sendable {}
