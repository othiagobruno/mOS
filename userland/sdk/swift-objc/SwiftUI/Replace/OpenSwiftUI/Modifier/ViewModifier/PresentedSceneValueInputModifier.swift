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
import Foundation

// mOS: as janelas abertas com um valor. Cada janela do grupo guarda o próprio valor numa caixa, e o conteúdo é feito
// com um Binding para ela. O tipo do valor e o decodificador ficam no grupo para o openWindow(value:).
final class _MOSValorDaJanela<D> {
    var valor: D?
    init() {}
}

@available(OpenSwiftUI_v4_0, *)
extension WindowGroup {
    nonisolated public init<D, C>(for type: D.Type, @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        let caixa = _MOSValorDaJanela<D>()
        let valor = Binding<D?>(get: { caixa.valor }, set: { caixa.valor = $0 })
        self.content = .eager(PresentedWindowContent<D, C>(conteudo: content(valor)))
        self.presentationDataType = D.self
        self.decoder = { dados in
            (try? JSONDecoder().decode(D.self, from: dados)).map { AnyHashable($0) }
        }
    }

    nonisolated public init<D, C>(id: String, for type: D.Type, @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(for: type, content: content)
        self.id = id
    }

    @_disfavoredOverload
    nonisolated public init<D, C>(_ title: Text, for type: D.Type, @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(for: type, content: content)
        self.title = title
    }

    @_disfavoredOverload
    nonisolated public init<D, C>(_ title: Text, id: String, for type: D.Type,
                                  @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(for: type, content: content)
        self.title = title
        self.id = id
    }

    nonisolated public init<D, C>(_ titleKey: LocalizedStringKey, for type: D.Type,
                                  @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(titleKey), for: type, content: content)
    }

    nonisolated public init<D, C>(_ titleKey: LocalizedStringKey, id: String, for type: D.Type,
                                  @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(titleKey), id: id, for: type, content: content)
    }

    @_disfavoredOverload
    nonisolated public init<S, D, C>(_ title: S, for type: D.Type, @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, S: StringProtocol, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(title), for: type, content: content)
    }

    @_disfavoredOverload
    nonisolated public init<S, D, C>(_ title: S, id: String, for type: D.Type,
                                     @ViewBuilder content: @escaping (Binding<D?>) -> C)
        where Content == PresentedWindowContent<D, C>, S: StringProtocol, D: Decodable, D: Encodable, D: Hashable, C: View {
        self.init(Text(title), id: id, for: type, content: content)
    }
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
