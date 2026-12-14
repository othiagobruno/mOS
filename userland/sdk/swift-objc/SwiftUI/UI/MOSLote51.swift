// mOS — lote 51 do SwiftUI: mais nomes que os apps do corpus importam (docs/swiftui-imports-faltam.tsv), vários deles
// SPI que só estão no SwiftUI.tbd. Tudo é geral:
//  - BarMagicPocketStyle e os modificadores de bolso das barras: o mOS não tem bolso de rolagem nas barras, a view fica
//    igual;
//  - PresentationKind e EnvironmentValues.presentationKind: as apresentações do mOS não marcam o ambiente (nenhuma);
//  - ScrollViewProxy.setContentOffset e scrollTo(rect:anchor:): o leitor de rolagem do mOS só rola por id, então os
//    dois não rolam;
//  - Solarium.isEnabled é falso: o mOS desenha sem o vidro do macOS 26;
//  - NavigationLinkButtonStyle (.navigationLink): o botão com o rótulo da configuração;
//  - runTest dos hosts (testes de desempenho do XCTest): sem efeito.
public import Foundation
public import CoreGraphics
public import OpenSwiftUICore
@_spi(Private) import OpenSwiftUICore

// MARK: - bolso das barras

public struct BarMagicPocketStyle: Sendable, Equatable {
    var flutuante: Bool
    public static var automatic: BarMagicPocketStyle { BarMagicPocketStyle(flutuante: false) }
    public static var floating: BarMagicPocketStyle { BarMagicPocketStyle(flutuante: true) }
}

@available(macOS 13.0, *)
extension View {
    nonisolated public func barPocket_v1(style: BarMagicPocketStyle) -> some View { self }
    nonisolated public func scrollPocketTag_v1(style: BarMagicPocketStyle) -> some View { self }
}

// MARK: - tipo de apresentação

public struct PresentationKind: Sendable, Hashable {
    var bruto: Int
    public static var popover: PresentationKind { PresentationKind(bruto: 1) }
    public static var sheet: PresentationKind { PresentationKind(bruto: 2) }
    public static func == (a: PresentationKind, b: PresentationKind) -> Bool { a.bruto == b.bruto }
}

extension EnvironmentValues {
    public var presentationKind: PresentationKind { PresentationKind(bruto: 0) }
}

// MARK: - rolagem

extension ScrollViewProxy {
    public func setContentOffset(_ offset: CGPoint) {}
    public func scrollTo(rect: CGRect, anchor: UnitPoint? = nil) {}
}

extension ScrollView {
    public var scrollsContentToBeginningInRightToLeft: Bool {
        get { false }
        set {}
    }
}

extension Canvas {
    public var rendersFirstFrameAsynchronously: Bool {
        get { false }
        set {}
    }
}

// MARK: - vidro

extension Solarium {
    public static var isEnabled: Bool { false }
}

extension Glass {
    /// O vidro que se ajusta ao conteúdo. O mOS não desenha vidro: o mesmo vidro.
    public func flexible(_ isEnabled: Bool = true) -> Glass { self }
}

// MARK: - estilo de botão de link de navegação

public struct NavigationLinkButtonStyle<Destination>: PrimitiveButtonStyle {
    public func makeBody(configuration: Configuration) -> some View {
        Button(configuration)
    }
}

extension PrimitiveButtonStyle where Self == NavigationLinkButtonStyle<Never> {
    public static var navigationLink: NavigationLinkButtonStyle<Never> { NavigationLinkButtonStyle() }
}

// MARK: - tipos internos do SDK que os apps referenciam pelo descritor

public struct _GridCellRangeModifier {}
public struct _BackdropEffectPlaceholder {}
public struct _BackdropGroupEffect: ViewModifier {
    public func body(content: Content) -> some View { content }
}

// MARK: - testes de desempenho

extension NSHostingView {
    public func runTest(_ name: String, options: [AnyHashable: Any]) {}
}

extension NSHostingController {
    public func runTest(_ name: String, options: [AnyHashable: Any]) {}
}
