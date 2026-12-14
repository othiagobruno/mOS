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
