//
//  PresentedSceneValueInputModifier.swift
//  mOS: substitui o do upstream para o PresentedWindowContent ser genérico.
//  OpenSwiftUI
//
//  Audited for 6.5.4
//  Status: TODO
//  ID: 16926B370582AC5E886A9B0FCFCEA0ED (SwiftUI?)

import OpenAttributeGraphShims
import OpenSwiftUICore

extension WindowGroup {
    // TODO
}

// mOS: o conteúdo de uma janela aberta com um valor (WindowGroup(for:)), genérico como o da Apple: a view feita do
// valor apresentado. O upstream tinha um esboço não genérico.
@available(OpenSwiftUI_v4_0, *)
public struct PresentedWindowContent<Data, Content>: View where Data: Decodable, Data: Encodable, Data: Hashable, Content: View {
    let conteudo: Content

    package init(conteudo: Content) {
        self.conteudo = conteudo
    }

    nonisolated public var body: some View { conteudo }
}

// MARK: - PresentedSceneValueInput

private struct PresentedSceneValueInput: ViewInput {
    static var defaultValue: OptionalAttribute<AnyHashable?> { .init() }
}

// MARK: - PresentedSceneValueInputModifier

extension View {
    func presentedSceneValue(
        _ value: AnyHashable?
    ) -> some View {
        modifier(PresentedSceneValueInputModifier(presentedValue: value))
    }
}

private struct PresentedSceneValueInputModifier: ViewInputsModifier {
    var presentedValue: AnyHashable?

    static func _makeViewInputs(
        modifier: _GraphValue<Self>,
        inputs: inout _ViewInputs
    ) {
        inputs[PresentedSceneValueInput.self] = .init(modifier.value.presentedValue)
    }
}
