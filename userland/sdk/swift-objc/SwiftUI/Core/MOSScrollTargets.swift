// mOS — o registro de alvos de rolagem que o ScrollViewReader/ScrollViewProxy (SwiftUI/UI/MOSScrollReader.swift) usa.
// O ScrollViewReader põe um _MOSScrollTargets no ambiente; cada `.id(_:)` dentro dele (IDView, substituído em
// Replace/OpenSwiftUICore/View/DynamicView/IDView.swift) anota o próprio quadro global a cada render, e cada ScrollView
// do mOS dentro dele anota o seu slot. O scrollTo cruza os dois. Mora no Core porque o IDView mora no Core.
#if !OPENSWIFTUI_SWIFTUI_RENDERER
package import Foundation

package final class _MOSScrollTargets {
    /// quadro global (no último render) de cada view com `.id(_:)`
    package var frames: [AnyHashable: CGRect] = [:]
    /// os slots das ScrollView do mOS dentro do leitor (o tipo concreto mora no módulo de UI)
    package var slots: [_MOSWeakObject] = []

    package init() {}

    package func note(_ id: AnyHashable, _ frame: CGRect) { frames[id] = frame }

    package func addSlot(_ slot: AnyObject) {
        slots.removeAll { $0.object == nil || $0.object === slot }
        slots.append(_MOSWeakObject(slot))
    }
}

package final class _MOSWeakObject {
    package weak var object: AnyObject?
    package init(_ object: AnyObject) { self.object = object }
}

private struct _MOSScrollTargetsKey: EnvironmentKey {
    static var defaultValue: _MOSScrollTargets? { nil }
}

extension EnvironmentValues {
    package var _mosScrollTargets: _MOSScrollTargets? {
        get { self[_MOSScrollTargetsKey.self] }
        set { self[_MOSScrollTargetsKey.self] = newValue }
    }
}

/// A sonda atrás do conteúdo de um `.id(_:)`: anota o quadro global no registro global MOSIDFrames
/// (Core/MOSIDFrames.swift, vale para a janela inteira) e, dentro de um ScrollViewReader, também no registro dele.
package struct _MOSScrollIDProbe<ID>: View where ID: Hashable {
    var id: ID
    @Environment(\._mosScrollTargets) private var targets

    package init(id: ID) { self.id = id }

    package var body: some View {
        GeometryReader { proxy in
            _MOSScrollIDNote(targets: targets, id: AnyHashable(id), frame: proxy.frame(in: .global))
        }
    }
}

private struct _MOSScrollIDNote: View {
    init(targets: _MOSScrollTargets?, id: AnyHashable, frame: CGRect) {
        MOSIDFrames.frames[id] = frame
        targets?.note(id, frame)
    }

    var body: some View { Color.clear }
}
#endif
