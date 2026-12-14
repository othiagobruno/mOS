// mOS — lote 48 do SwiftUI: nomes públicos do SwiftUI do macOS que o mOS ainda não exportava, com as assinaturas do
// x86_64-apple-macos.swiftinterface.
//  - Gestos com inputKinds: o mOS só tem mouse e trackpad, que entram em .all. Cada init repassa para o que já existe.
//  - RectangleCornerRadii[corner:]: o raio do canto pedido.
//  - ToolbarContent.hidden/contentMarginsRemoved/visibilityPriority e CustomizableToolbarContent.visibilityPriority/
//    defaultCustomization(_:options:). hidden tira o item da barra. Os outros devolvem o conteúdo como veio, porque a
//    barra do mOS não tem margens por item, prioridade de visibilidade nem personalização.
//  - BorderlessButtonMenuStyle(showsMenuIndicator:): o menu sem borda do mOS sempre desenha a seta.
public import Foundation
public import CoreGraphics
public import AppKit
public import OpenSwiftUICore

// MARK: - gestos com inputKinds

@available(macOS 26.0, *)
extension DragGesture {
    @MainActor @preconcurrency
    public init(minimumDistance: CGFloat = 10, coordinateSpace: some CoordinateSpaceProtocol = .local,
                inputKinds: GestureInputKinds = .all) {
        self.init(minimumDistance: minimumDistance, coordinateSpace: coordinateSpace)
    }
}

@available(macOS 26.0, *)
extension LongPressGesture {
    nonisolated public init(minimumDuration: Double = 0.5, maximumDistance: CGFloat = 10,
                            inputKinds: GestureInputKinds = .all) {
        self.init(minimumDuration: minimumDuration, maximumDistance: maximumDistance)
    }
}

@available(macOS 26.0, *)
extension SpatialTapGesture {
    nonisolated public init(count: Int = 1, coordinateSpace: some CoordinateSpaceProtocol = .local,
                            inputKinds: GestureInputKinds = .all) {
        self.init(count: count, coordinateSpace: coordinateSpace)
    }
}

@available(macOS 26.0, *)
extension RotateGesture {
    nonisolated public init(minimumAngleDelta: Angle = .degrees(1), inputKinds: GestureInputKinds = .all) {
        self.init(minimumAngleDelta: minimumAngleDelta)
    }
}

@available(macOS 26.0, *)
extension MagnifyGesture {
    nonisolated public init(minimumScaleDelta: CGFloat = 0.01, inputKinds: GestureInputKinds = .all) {
        self.init(minimumScaleDelta: minimumScaleDelta)
    }
}

// MARK: - RectangleCornerRadii[corner:]

@available(macOS 26.0, *)
extension RectangleCornerRadii {
    public subscript(corner: Edge.Corner) -> CGFloat {
        switch corner {
        case .topLeading: return topLeading
        case .topTrailing: return topTrailing
        case .bottomLeading: return bottomLeading
        case .bottomTrailing: return bottomTrailing
        @unknown default: return 0
        }
    }
}

// MARK: - barra de ferramentas

/// O ToolbarContent com o ajuste do mOS: escondido, sai da barra; o resto não muda nada.
@available(macOS 11.0, *)
public struct _MOSToolbarSimples<Content>: ToolbarContent where Content: ToolbarContent {
    var conteudo: Content
    var escondido: Bool
    public var body: Never { return Swift.fatalError("_MOSToolbarSimples não tem body") }
    public var _mosToolbarItems: [_MOSToolbarItem] { escondido ? [] : conteudo._mosToolbarItems }
}

@available(macOS 26.0, *)
extension ToolbarContent {
    nonisolated public func hidden(_ hidden: Bool = true) -> some ToolbarContent {
        _MOSToolbarSimples(conteudo: self, escondido: hidden)
    }
    nonisolated public func contentMarginsRemoved(_ removed: Bool = true) -> some ToolbarContent {
        _MOSToolbarSimples(conteudo: self, escondido: false)
    }
}

@available(macOS 26.1, *)
extension ToolbarContent {
    @MainActor @preconcurrency
    public func visibilityPriority(_ priority: ToolbarItemVisibilityPriority) -> some ToolbarContent {
        _MOSToolbarSimples(conteudo: self, escondido: false)
    }
}

@available(macOS 13.0, *)
extension CustomizableToolbarContent {
    public func defaultCustomization(_ defaultVisibility: Visibility = .automatic,
                                     options: ToolbarCustomizationOptions = []) -> some CustomizableToolbarContent {
        _mosAjustado(escondido: defaultVisibility == .hidden)
    }
}

@available(macOS 26.1, *)
extension CustomizableToolbarContent {
    public func visibilityPriority(_ priority: ToolbarItemVisibilityPriority) -> some CustomizableToolbarContent {
        _mosAjustado()
    }
}

// MARK: - estilos

@available(macOS 14.0, *)
extension BorderlessButtonMenuStyle {
    nonisolated public init(showsMenuIndicator: Bool) { self.init() }
}
