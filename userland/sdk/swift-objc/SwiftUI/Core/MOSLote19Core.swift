// mOS: lote 19 do SwiftUICore, modificadores de View que o SDK exporta e o mOS ainda não tinha.
public import Foundation

@available(OpenSwiftUI_v1_0, *)
extension View {
    // usado pelo código @inlinable dos apps antigos (fixedSize sem argumentos)
    @usableFromInline
    nonisolated internal func _fixedSize() -> some View { fixedSize() }

    // o vidro do macOS 26 com um id só Hashable (a forma Hashable & Sendable está no lote 14). O mOS não
    // desenha o vidro unido: a view fica como está.
    @available(macOS 26.0, *)
    public func glassEffectUnion<ID: Hashable>(id: ID?, namespace: Namespace.ID) -> some View { self }

    // O SDK espelha só as formas e os desenhos que pedem isso. O mOS ainda não espelha o conteúdo num layout
    // da direita para a esquerda, então a view fica como está.
    @available(macOS 14.0, *)
    nonisolated public func layoutDirectionBehavior(_ behavior: LayoutDirectionBehavior) -> some View {
        modifier(_LayoutDirectionBehaviorEffect(behavior: behavior))   // MOSLote40Core.swift
    }
}
