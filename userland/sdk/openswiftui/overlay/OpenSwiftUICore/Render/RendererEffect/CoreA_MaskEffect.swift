//
//  CoreA_MaskEffect.swift
//  OpenSwiftUICore
//
//  mOS: `_MaskEffect`, `_MaskAlignmentEffect` e os `View.mask(_:)` / `View.mask(alignment:_:)` do SwiftUICore,
//  que o OpenSwiftUI (808ef19d) não tem. Assinaturas do SwiftUICore.swiftinterface do SDK; o corpo é do mOS.
//
//  Como funciona: o conteúdo é montado como num efeito de renderização (posição do contêiner = origem do efeito) e a
//  máscara entra como camada secundária, posicionada pelo mesmo SecondaryLayerGeometryQuery do `overlay` (com o
//  alinhamento pedido; sem alinhamento, centralizada). A DisplayList do resultado é um item só,
//  `.effect(.mask(máscara), conteúdo)`, no quadro do conteúdo. As outras preferências e o layout vêm só do conteúdo:
//  a máscara não ocupa espaço, não recebe toques e não publica preferências, como na Apple.

package import OpenCoreGraphicsShims
package import OpenAttributeGraphShims

// MARK: - _MaskEffect

/// Mascara a view com o canal alfa de outra view (a máscara ocupa o quadro do conteúdo, centralizada).
@available(OpenSwiftUI_v1_0, *)
@frozen
public struct _MaskEffect<Mask>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Mask: View {
    public var mask: Mask

    @inlinable
    public init(mask: Mask) {
        self.mask = mask
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_MaskEffect<Mask>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        _mosMakeMaskedView(
            mask: modifier[offset: { .of(&$0.mask) }].value,
            alignment: nil,
            inputs: inputs,
            body: body
        )
    }

    public typealias Body = Never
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

/// Mascara a view com o canal alfa de outra view, alinhada dentro do quadro do conteúdo.
@available(OpenSwiftUI_v3_0, *)
@frozen
public struct _MaskAlignmentEffect<Mask>: ViewModifier, MultiViewModifier, PrimitiveViewModifier where Mask: View {
    public var alignment: Alignment

    public var mask: Mask

    @inlinable
    public init(alignment: Alignment, mask: Mask) {
        self.mask = mask
        self.alignment = alignment
    }

    nonisolated public static func _makeView(
        modifier: _GraphValue<_MaskAlignmentEffect<Mask>>,
        inputs: _ViewInputs,
        body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
    ) -> _ViewOutputs {
        _mosMakeMaskedView(
            mask: modifier[offset: { .of(&$0.mask) }].value,
            alignment: modifier[offset: { .of(&$0.alignment) }].value,
            inputs: inputs,
            body: body
        )
    }

    public typealias Body = Never
}

@available(*, unavailable)
extension _MaskAlignmentEffect: Sendable {}

// MARK: - View + mask

@available(OpenSwiftUI_v3_0, *)
extension View {
    /// Mascara esta view com o canal alfa da view dada.
    ///
    /// As partes opacas da máscara deixam o conteúdo aparecer; as transparentes o escondem. A máscara é posicionada
    /// dentro do quadro desta view segundo `alignment` e não muda o layout.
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
    @available(iOS, deprecated: 100000.0, message: "Use overload where mask accepts a @ViewBuilder instead.")
    @available(macOS, deprecated: 100000.0, message: "Use overload where mask accepts a @ViewBuilder instead.")
    @available(tvOS, deprecated: 100000.0, message: "Use overload where mask accepts a @ViewBuilder instead.")
    @available(watchOS, deprecated: 100000.0, message: "Use overload where mask accepts a @ViewBuilder instead.")
    @available(visionOS, deprecated: 100000.0, message: "Use overload where mask accepts a @ViewBuilder instead.")
    @inlinable
    nonisolated public func mask<Mask>(_ mask: Mask) -> some View where Mask: View {
        modifier(_MaskEffect(mask: mask))
    }
}

// MARK: - montagem

/// Conteúdo mascarado por uma camada secundária (comum a `_MaskEffect` e `_MaskAlignmentEffect`).
package func _mosMakeMaskedView<Mask>(
    mask: Attribute<Mask>,
    alignment: Attribute<Alignment>?,
    inputs: _ViewInputs,
    body: @escaping (_Graph, _ViewInputs) -> _ViewOutputs
) -> _ViewOutputs where Mask: View {
    guard inputs.needsGeometry || inputs.preferences.requiresDisplayList else {
        return body(_Graph(), inputs)
    }
    // conteúdo: coordenadas da DisplayList relativas à origem do efeito (como _RendererEffect)
    var contentInputs = inputs
    contentInputs.base.pushStableIndex(0)
    if inputs.needsGeometry {
        contentInputs.containerPosition = inputs.animatedPosition()
    }
    var outputs = body(_Graph(), contentInputs)
    guard inputs.preferences.requiresDisplayList else {
        return outputs
    }
    // máscara: camada secundária no quadro do conteúdo, só com a DisplayList
    var maskInputs = inputs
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
    maskInputs.containerPosition = inputs.animatedPosition()
    maskInputs.base.pushStableIndex(1)
    let maskOutputs = Mask.makeDebuggableView(view: .init(mask), inputs: maskInputs)
    geometry.mutateBody(as: SecondaryLayerGeometryQuery.self, invalidating: true) { query in
        query.$secondaryLayoutComputer = maskOutputs.layoutComputer
    }
    let identity = DisplayList.Identity()
    inputs.pushIdentity(identity)
    outputs.displayList = Attribute(
        _MOSMaskDisplayList(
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

/// O item `.effect(.mask(máscara), conteúdo)` no quadro do conteúdo.
private struct _MOSMaskDisplayList: Rule, AsyncAttribute {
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
        let version = DisplayList.Version(forUpdate: ())
        let frame = CGRect(
            origin: CGPoint(position - containerPosition),
            size: size.value
        )
        // máscara vazia esconde o conteúdo inteiro (alfa zero em todo o quadro)
        var item = DisplayList.Item(
            .effect(.mask(mask ?? .init()), content),
            frame: frame,
            identity: identity,
            version: version
        )
        item.canonicalize(options: options)
        return DisplayList(item)
    }
}
