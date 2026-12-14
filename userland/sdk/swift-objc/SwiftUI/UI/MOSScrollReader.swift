// mOS — ScrollViewReader e ScrollViewProxy (o OpenSwiftUI não tem). Assinaturas do SwiftUI.swiftinterface: o
// ScrollViewReader é @frozen com só o closure `content` (o init é inline no app), o proxy é opaco.
// scrollTo(id) acha a view marcada com `.id(id)` pelo quadro que o IDView mede (Core/MOSIDFrames.swift) e rola o
// menor ScrollView do mOS que a contém (MOSScrollHub.scroll). Diferente da Apple: os ids dos ForEach (sem `.id`) não
// entram, e a busca vale para a janela inteira, não só para o conteúdo deste leitor.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
public import OpenSwiftUICore
import Foundation

@available(macOS 11.0, *)
public struct ScrollViewProxy {
    init() {}

    public func scrollTo<ID>(_ id: ID, anchor: UnitPoint? = nil) where ID: Hashable {
        guard let frame = MOSIDFrames.frames[AnyHashable(id)] else { return }
        MOSScrollHub.scroll(toGlobal: frame, anchor: anchor)
    }
}

@available(macOS 11.0, *)
@frozen
public struct ScrollViewReader<Content>: View where Content: View {
    public var content: (ScrollViewProxy) -> Content

    @inlinable
    public init(@ViewBuilder content: @escaping (ScrollViewProxy) -> Content) {
        self.content = content
    }

    public var body: some View {
        content(ScrollViewProxy())
    }
}
#endif
