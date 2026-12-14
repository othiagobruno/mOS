// mOS — lote 47 do SwiftUI (Core): nomes públicos do SwiftUICore do macOS que os apps instalados num Mac importam
// (docs/swiftui-imports-faltam.tsv), com os nomes do x86_64-apple-macos.swiftinterface do SwiftUICore.
//  - SymbolVariableValueMode (.color, .draw), o valor de ambiente e os modificadores de View e Image. O mOS desenha os
//    símbolos sem o valor variável: o modo fica guardado no ambiente para quem o lê.
//  - LayoutSubview.containerValues: os traços da subview, como no Subview.containerValues.
//  - GeometryProxy.containerCornerInsets: as janelas e os contêineres do mOS têm cantos retos, então os quatro
//    raios são zero.
public import Foundation
public import CoreGraphics

// MARK: - SymbolVariableValueMode

@available(macOS 26.0, *)
public struct SymbolVariableValueMode: Equatable, Sendable {
    let desenha: Bool
    public static let color = SymbolVariableValueMode(desenha: false)
    public static let draw = SymbolVariableValueMode(desenha: true)
    public static func == (a: SymbolVariableValueMode, b: SymbolVariableValueMode) -> Bool { a.desenha == b.desenha }
}

@available(macOS 26.0, *)
private struct _MOSSymbolVariableValueModeKey: EnvironmentKey {
    static var defaultValue: SymbolVariableValueMode? { nil }
}

@available(macOS 26.0, *)
extension EnvironmentValues {
    public var symbolVariableValueMode: SymbolVariableValueMode? {
        get { self[_MOSSymbolVariableValueModeKey.self] }
        set { self[_MOSSymbolVariableValueModeKey.self] = newValue }
    }
}

@available(macOS 26.0, *)
extension View {
    nonisolated public func symbolVariableValueMode(_ mode: SymbolVariableValueMode?) -> some View {
        environment(\.symbolVariableValueMode, mode)
    }
}

// MARK: - LayoutSubview.containerValues

@available(macOS 15.0, *)
extension LayoutSubview {
    public var containerValues: ContainerValues {
        ContainerValues(base: proxy.traits ?? ViewTraitCollection())
    }
}

// MARK: - GeometryProxy.containerCornerInsets

@available(macOS 26.0, *)
extension GeometryProxy {
    public var containerCornerInsets: RectangleCornerInsets { RectangleCornerInsets() }
}

// MARK: - TupleContent
// O resultado do buildBlock do SDK do macOS 27 (ViewBuilder e os construtores de conteúdo): um pacote de conteúdos.
// Como View, o grafo é o do TupleView com a mesma tupla.

@available(macOS 26.0, *)
@frozen public struct TupleContent<each Content> {
    public var content: (repeat each Content)

    @inlinable public init(_ content: (repeat each Content)) {
        self.content = content
    }

    @_disfavoredOverload @inlinable public init(_ content: repeat each Content) {
        self.init((repeat each content))
    }

    public var body: Never { fatalError("TupleContent não tem body") }
}

@available(macOS 26.0, *)
extension TupleContent: Sendable where repeat each Content: Sendable {}

@available(macOS 26.0, *)
extension TupleContent: View where repeat each Content: View {
    // o mesmo layout do TupleView<(repeat each Content)> (um campo, a tupla): o valor do grafo é convertido direto. Uma
    // key path para o TupleView montaria a metadata pelo nome mangled, e o runtime recusa o pacote ("Pack expansion
    // count type should be a pack")
    nonisolated public static func _makeView(view: _GraphValue<TupleContent<repeat each Content>>,
                                             inputs: _ViewInputs) -> _ViewOutputs {
        TupleView<(repeat each Content)>._makeView(view: view.unsafeBitCast(to: TupleView<(repeat each Content)>.self), inputs: inputs)
    }

    nonisolated public static func _makeViewList(view: _GraphValue<TupleContent<repeat each Content>>,
                                                 inputs: _ViewListInputs) -> _ViewListOutputs {
        TupleView<(repeat each Content)>._makeViewList(view: view.unsafeBitCast(to: TupleView<(repeat each Content)>.self), inputs: inputs)
    }

    nonisolated public static func _viewListCount(inputs: _ViewListCountInputs) -> Int? {
        TupleView<(repeat each Content)>._viewListCount(inputs: inputs)
    }

    public typealias Body = Never
}
