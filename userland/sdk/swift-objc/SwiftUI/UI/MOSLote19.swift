// mOS: lote 19 do SwiftUI, modificadores de View com tipos que moram no módulo de UI.
public import Foundation
public import OpenSwiftUICore

@available(macOS 26.0, *)
extension View {
    /// A forma do contêiner a partir de uma forma retangular com cantos (os cantos concêntricos de dentro a seguem).
    nonisolated public func containerShape(_ shape: some RoundedRectangularShape) -> some View {
        modifier(_ContainerRoundedRectangularShapeModifier(shape: shape))
    }

    /// A estratégia de alinhamento de várias linhas. O mOS alinha pelo layout nas duas estratégias.
    nonisolated public func multilineTextAlignment(strategy: Text.AlignmentStrategy) -> some View { self }

    /// A estratégia da direção de escrita. O mOS segue o layout nas duas estratégias.
    nonisolated public func writingDirection(strategy: Text.WritingDirectionStrategy) -> some View { self }
}
