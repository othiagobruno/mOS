// mOS — popoverCore(isPresented:attachmentAnchor:arrowEdges:isDetachable:content:) do SwiftUI.framework.
// Na Apple o popover(isPresented:attachmentAnchor:arrowEdge: Edge?, content:) público é @export(implementation):
// o corpo dele fica no binário do app, que chama esta função (@usableFromInline) direto. Aqui ela leva ao popover
// do mOS (MOSContainers.swift), com a seta na primeira borda pedida (topo se nenhuma).
public import Foundation
public import OpenSwiftUICore

@available(macOS 10.15, *)
extension View {
    @usableFromInline
    func popoverCore<Content>(
        isPresented: Binding<Bool>,
        attachmentAnchor: PopoverAttachmentAnchor,
        arrowEdges: Edge.Set?,
        isDetachable: Bool,
        @ViewBuilder content: @escaping () -> Content
    ) -> some View where Content: View {
        popover(isPresented: isPresented, attachmentAnchor: attachmentAnchor, arrowEdge: _mosPopoverEdge(arrowEdges), content: content)
    }
}

/// A borda da seta: a primeira do conjunto na ordem topo, baixo, esquerda, direita.
func _mosPopoverEdge(_ edges: Edge.Set?) -> Edge {
    guard let edges else { return .top }
    if edges.contains(.top) { return .top }
    if edges.contains(.bottom) { return .bottom }
    if edges.contains(.leading) { return .leading }
    if edges.contains(.trailing) { return .trailing }
    return .top
}
