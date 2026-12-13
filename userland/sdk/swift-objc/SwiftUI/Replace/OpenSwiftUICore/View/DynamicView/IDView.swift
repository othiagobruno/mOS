// mOS — cópia do IDView.swift do OpenSwiftUI (MIT). Única mudança: o conteúdo de um `.id(_:)` ganha por trás uma
// sonda (_MOSScrollIDProbe, SwiftUI/Core/MOSScrollTargets.swift) que, dentro de um ScrollViewReader, anota o quadro
// da view com aquele id para o ScrollViewProxy.scrollTo(_:anchor:) achar. Fora de um ScrollViewReader a sonda é vazia.
//
//  IDView.swift
//  OpenSwiftUICore
//
//  Audited for 6.5.4
//  Status: Complete
//  ID: D4C7BC89F06A89A4754FA9F578FD2C57 (SwiftUI)
//  ID: ADF2FC9997986A8A2C672C0F3AA33367 (SwiftUICore)

package import OpenAttributeGraphShims

// MARK: - IDView

@available(OpenSwiftUI_v1_0, *)
@usableFromInline
@frozen
package struct IDView<Content, ID>: View where Content: View, ID: Hashable {
    @usableFromInline
    var content: Content

    @usableFromInline
    var id: ID

    @inlinable
    package init(_ content: Content, id: ID) {
        self.content = content
        self.id = id
    }

    @usableFromInline
    package var body: Never {
        bodyError()
    }
}

@available(*, unavailable)
extension IDView : Sendable {}

// MARK: - IDView + View extension

extension View {
    /// Binds a view's identity to the given proxy value.
    ///
    /// When the proxy value specified by the `id` parameter changes, the
    /// identity of the view — for example, its state — is reset.
    @available(OpenSwiftUI_v1_0, *)
    @inlinable
    nonisolated public func id<ID>(_ id: ID) -> some View where ID: Hashable {
        return IDView(self, id: id)
    }
}

// MARK: - IDView + makeView implementation

@available(OpenSwiftUI_v1_0, *)
extension IDView {
    @usableFromInline
    package static func _makeView(view: _GraphValue<Self>, inputs: _ViewInputs) -> _ViewOutputs {
        if _SemanticFeature_v2.isEnabled {
            return makeImplicitRoot(view: view, inputs: inputs)
        } else {
            let id = view.value[offset: { .of(&$0.id) }]
            let phase = IDPhase(id: id, phase: inputs.viewPhase, lastID: nil, delta: 0)
            var inputs = inputs
            inputs.viewPhase = Attribute(phase)
            let probed = _GraphValue(Attribute(_MOSProbedIDContent(view: view.value)))
            return ModifiedContent<Content, _BackgroundModifier<_MOSScrollIDProbe<ID>>>.makeDebuggableView(view: probed, inputs: inputs)
        }
    }
}

// MARK: - IDPhase

private struct IDPhase<ID>: StatefulRule, AsyncAttribute where ID: Hashable {
    @Attribute var id: ID

    @Attribute var phase: _GraphInputs.Phase

    var lastID: ID?

    var delta: UInt32

    init(id: Attribute<ID>, phase: Attribute<_GraphInputs.Phase>, lastID: ID?, delta: UInt32) {
        self._id = id
        self._phase = phase
        self.lastID = lastID
        self.delta = delta
    }

    typealias Value = _GraphInputs.Phase

    mutating func updateValue() {
        if lastID != id {
            if lastID != nil {
                delta.unsafeIncrement()
            }
            lastID = id
        }
        var phase = phase
        phase.resetSeed &+= delta
        value = phase
    }
}

// MARK: - IDView + makeViewList implementation

@available(OpenSwiftUI_v1_0, *)
extension IDView {
    @usableFromInline
    package static func _makeViewList(view: _GraphValue<Self>, inputs: _ViewListInputs) -> _ViewListOutputs {
        makeDynamicViewList(metadata: (), view: view, inputs: inputs)
    }

    @available(OpenSwiftUI_v2_0, *)
    @usableFromInline
    package static func _viewListCount(inputs: _ViewListCountInputs) -> Int? {
        Content._viewListCount(inputs: inputs)
    }
}

// MARK: - IDView + DynamicView

extension IDView: DynamicView {
    package static var canTransition: Bool { true }

    package static var traitKeysDependOnView: Bool { false }

    package static func makeID() -> ID { _openSwiftUIBaseClassAbstractMethod() }

    package func childInfo(metadata: ()) -> (any Any.Type, ID?) {
        (Content.self, id)
    }

    package func makeChildView(metadata: (), view: Attribute<Self>, inputs: _ViewInputs) -> _ViewOutputs {
        _openSwiftUIBaseClassAbstractMethod()
    }

    package func makeChildViewList(metadata: (), view: Attribute<Self>, inputs: _ViewListInputs) -> _ViewListOutputs {
        var inputs = inputs
        inputs.base.pushStableID(id)
        let view = _GraphValue(CachedView(view: view, id: id))
        return ModifiedContent<Content, _BackgroundModifier<_MOSScrollIDProbe<ID>>>.makeDebuggableViewList(view: view, inputs: inputs)
    }

    package typealias Metadata = ()
}

// MARK: - CachedView

private struct CachedView<Content, ID>: StatefulRule, AsyncAttribute where Content: View, ID: Hashable {
    @Attribute var view: IDView<Content, ID>
    let id: ID

    typealias Value = ModifiedContent<Content, _BackgroundModifier<_MOSScrollIDProbe<ID>>>

    func updateValue() {
        if !hasValue || id == view.id {
            value = view.content.modifier(_BackgroundModifier(background: _MOSScrollIDProbe(id: id)))
        }
    }
}

// MARK: - mOS: conteúdo com a sonda de scrollTo

private struct _MOSProbedIDContent<Content, ID>: Rule, AsyncAttribute where Content: View, ID: Hashable {
    @Attribute var view: IDView<Content, ID>

    var value: ModifiedContent<Content, _BackgroundModifier<_MOSScrollIDProbe<ID>>> {
        view.content.modifier(_BackgroundModifier(background: _MOSScrollIDProbe(id: view.id)))
    }
}
