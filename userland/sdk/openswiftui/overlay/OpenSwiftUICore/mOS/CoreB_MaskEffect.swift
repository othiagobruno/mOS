// mOS — View.mask: _MaskEffect (mask(_:), macOS 10.15) e _MaskAlignmentEffect (mask(alignment:_:), macOS 12).
// Entra no módulo OpenSwiftUICore (overlay de tools/build-swiftui-objc.py), onde moram ViewModifier e View, para os
// nomes mangled saírem como os do SwiftUICore ($s7SwiftUI11_MaskEffectV..., $s7SwiftUI20_MaskAlignmentEffectV...).
// O OpenSwiftUI do commit fixado não tem os dois tipos; o DisplayList dele já tem o efeito .mask(DisplayList), que o
// renderer do mOS (MOSDisplayListRenderer.swift) desenha como cobertura por alfa.
//
// Como no macOS: o conteúdo mantém o próprio layout; a máscara é uma camada secundária (como o overlay) proposta com o
// tamanho do conteúdo e alinhada por `alignment`; só o alfa do que a máscara desenha conta. Das saídas da máscara só
// o DisplayList é usado (as preferências dela não sobem).

import Foundation
import OpenAttributeGraphShims

// MARK: - _MaskEffect

@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _MaskEffect<Mask>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Mask: View {
    public var mask: Mask

    @inlinable
    nonisolated public init(mask: Mask) {
        self.mask = mask
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_MaskEffect<Mask>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        makeMaskedView(
            mask: modifier[offset: { .of(&$0.mask) }].value,
            alignment: nil,
            inputs: inputs,
            body: body
        )
    }
}

@available(*, unavailable)
extension _MaskEffect: Sendable {}

@available(OpenSwiftUI_v1_0, *)
extension _MaskEffect: Equatable where Mask: Equatable {
    nonisolated public static func == (a: _MaskEffect<Mask>, b: _MaskEffect<Mask>) -> Bool {
        a.mask == b.mask
    }
}

// MARK: - _MaskAlignmentEffect

@available(OpenSwiftUI_v3_0, *)
@frozen
public struct _MaskAlignmentEffect<Mask>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Mask: View {
    // a ordem dos campos é a do SwiftUICore (o tipo é @frozen: o app inline lê os campos por deslocamento)
    public var alignment: Alignment

    public var mask: Mask

    @inlinable
    nonisolated public init(alignment: Alignment, mask: Mask) {
        self.mask = mask
        self.alignment = alignment
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_MaskAlignmentEffect<Mask>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        makeMaskedView(
            mask: modifier[offset: { .of(&$0.mask) }].value,
            alignment: modifier[offset: { .of(&$0.alignment) }].value,
            inputs: inputs,
            body: body
        )
    }
}

@available(*, unavailable)
extension _MaskAlignmentEffect: Sendable {}

// MARK: - View.mask

@available(OpenSwiftUI_v3_0, *)
extension View {
    /// Mascara esta view com o canal alfa da view dada.
    @inlinable
    nonisolated public func mask<Mask>(
        alignment: Alignment = .center,
        @ViewBuilder _ mask: () -> Mask
    ) -> some View where Mask: View {
        modifier(_MaskAlignmentEffect(alignment: alignment, mask: mask()))
    }
}

@available(OpenSwiftUI_v1_0, *)
extension View {
    /// Mascara esta view com o canal alfa da view dada.
    @available(*, deprecated, message: "Use overload where mask accepts a @ViewBuilder instead.")
    @inlinable
    nonisolated public func mask<Mask>(_ mask: Mask) -> some View where Mask: View {
        modifier(_MaskEffect(mask: mask))
    }
}

// MARK: - montagem

private func makeMaskedView<M>(
    mask: Attribute<M>,
    alignment: Attribute<Alignment>?,
    inputs: _ViewInputs,
    body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
) -> _ViewOutputs where M: View {
    guard inputs.needsGeometry || inputs.preferences.requiresDisplayList else {
        return body(_Graph(), inputs)
    }
    // como num efeito de renderer: os filhos ficam relativos à origem do item do efeito
    var contentInputs = inputs
    if inputs.needsGeometry {
        contentInputs.containerPosition = inputs.animatedPosition()
    }
    contentInputs.base.pushStableIndex(0)
    var outputs = body(_Graph(), contentInputs)
    guard inputs.preferences.requiresDisplayList else {
        return outputs
    }

    // a máscara: camada secundária com a geometria do overlay, pedindo só o DisplayList
    var maskInputs = contentInputs
    maskInputs.preferences = PreferencesInputs(hostKeys: inputs.preferences.hostKeys)
    maskInputs.preferences.requiresDisplayList = true
    let geometry = Attribute(SecondaryLayerGeometryQuery(
        alignment: .init(alignment),
        layoutDirection: inputs.layoutDirection,
        primaryPosition: inputs.position,
        primarySize: inputs.size,
        primaryLayoutComputer: .init(outputs.layoutComputer),
        secondaryLayoutComputer: .init()
    ))
    maskInputs.position = geometry.origin()
    maskInputs.size = geometry.size()
    maskInputs.base.pushStableIndex(1)
    let maskOutputs = M.makeDebuggableView(view: _GraphValue(mask), inputs: maskInputs)
    geometry.mutateBody(as: SecondaryLayerGeometryQuery.self, invalidating: true) { query in
        query.$secondaryLayoutComputer = maskOutputs.layoutComputer
    }

    let identity = DisplayList.Identity()
    inputs.pushIdentity(identity)
    outputs.displayList = Attribute(
        MaskEffectDisplayList(
            identity: identity,
            position: inputs.animatedPosition(),
            size: inputs.animatedSize(),
            containerPosition: inputs.containerPosition,
            content: .init(outputs.displayList),
            mask: .init(maskOutputs.displayList),
            options: inputs.displayListOptions
        )
    )
    return outputs
}

// MARK: - MaskEffectDisplayList

/// Um item `.effect(.mask(máscara), conteúdo)` com o quadro do conteúdo (o mesmo que um efeito de renderer gera).
private struct MaskEffectDisplayList: Rule, AsyncAttribute {
    let identity: DisplayList.Identity
    @Attribute var position: ViewOrigin
    @Attribute var size: ViewSize
    @Attribute var containerPosition: ViewOrigin
    @OptionalAttribute var content: DisplayList?
    @OptionalAttribute var mask: DisplayList?
    let options: DisplayList.Options

    var value: DisplayList {
        let content = content ?? .init()
        guard !content.isEmpty else {
            return .init()
        }
        // máscara vazia: nada do conteúdo aparece (alfa zero em toda parte), como no macOS
        let maskList = mask ?? .init()
        let frame = CGRect(
            origin: CGPoint(position - containerPosition),
            size: size.value
        )
        var item = DisplayList.Item(
            .effect(.mask(maskList), content),
            frame: frame,
            identity: identity,
            version: DisplayList.Version(forUpdate: ())
        )
        item.canonicalize(options: options)
        return DisplayList(item)
    }
}
