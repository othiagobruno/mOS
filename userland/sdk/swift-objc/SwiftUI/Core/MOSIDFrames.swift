// mOS — quadro (em coordenadas globais) de cada view marcada com `.id(...)`, para o ScrollViewProxy.scrollTo do
// módulo UI (UI/MOSScrollReader.swift). O IDView do OpenSwiftUI (patch em tools/build-swiftui-objc.py, CORE_PATCHES)
// monta o conteúdo com um fundo que mede o quadro: o mesmo GeometryReader que o ScrollView do mOS usa para medir o
// conteúdo, sem mudar o layout.
package import OpenAttributeGraphShims
import Foundation

package enum MOSIDFrames {
    nonisolated(unsafe) package static var frames: [AnyHashable: CGRect] = [:]
}

package struct MOSIDFrameReporter: View {
    var id: AnyHashable

    package var body: some View {
        GeometryReader { g in
            MOSIDFrameNote(id: id, frame: g.frame(in: .global))
        }
    }
}

private struct MOSIDFrameNote: View {
    init(id: AnyHashable, frame: CGRect) {
        MOSIDFrames.frames[id] = frame
    }

    var body: some View { Color.clear }
}

package typealias MOSIDWrapped<Content: View> = ModifiedContent<Content, _BackgroundModifier<MOSIDFrameReporter>>

package func mosIDWrap<Content: View, ID: Hashable>(_ content: Content, _ id: ID) -> MOSIDWrapped<Content> {
    ModifiedContent(content: content, modifier: _BackgroundModifier(background: MOSIDFrameReporter(id: AnyHashable(id)),
                                                                     alignment: .center))
}

struct MOSIDWrapRule<Content: View, ID: Hashable>: Rule {
    @Attribute var view: IDView<Content, ID>

    var value: MOSIDWrapped<Content> { mosIDWrap(view.content, view.id) }
}
