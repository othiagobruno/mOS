// Quinto lote: estilos de botão de vidro e da barra de acessórios, o arrasto da janela, a pinça, o botão de ajuda e
// a lista agrupada com recuo.
public import Foundation
public import OpenSwiftUICore
public import CoreGraphics
public import AppKit

// MARK: - botões de vidro

/// Fundo de vidro de um botão (o vidro do mOS é o material de MOSContainers.swift).
private struct _MOSBotaoVidro: View {
    var configuracao: PrimitiveButtonStyleConfiguration
    var vidro: Glass
    var proeminente: Bool

    var body: some View {
        Button(configuracao)
            .buttonStyle(.plain)
            .padding(.horizontal, 12).padding(.vertical, 5)
            .foregroundColor(proeminente ? .white : nil)
            .background(Capsule().fill(proeminente ? (vidro.tint ?? Color.accentColor) : Color.clear))
            .glassEffect(vidro, in: Capsule())
    }
}

@available(macOS 26.0, *)
public struct GlassButtonStyle: PrimitiveButtonStyle {
    let vidro: Glass
    nonisolated public init() { vidro = .regular }
    @available(macOS 26.1, *)
    nonisolated public init(_ glass: Glass) { vidro = glass }
    nonisolated public func makeBody(configuration: Configuration) -> some View {
        MainActor.assumeIsolated { _MOSBotaoVidro(configuracao: configuration, vidro: vidro, proeminente: false) }
    }
}

@available(macOS 26.0, *)
public struct GlassProminentButtonStyle: PrimitiveButtonStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: Configuration) -> some View {
        MainActor.assumeIsolated { _MOSBotaoVidro(configuracao: configuration, vidro: .regular, proeminente: true) }
    }
}

@available(macOS 26.0, *)
extension PrimitiveButtonStyle where Self == GlassButtonStyle {
    nonisolated public static var glass: GlassButtonStyle { .init() }
}

@available(macOS 26.0, *)
extension PrimitiveButtonStyle where Self == GlassProminentButtonStyle {
    nonisolated public static var glassProminent: GlassProminentButtonStyle { .init() }
}

/// Botão da barra de acessórios: sem borda, com fundo leve quando ligado.
@available(macOS 14.0, *)
public struct AccessoryBarButtonStyle: PrimitiveButtonStyle {
    nonisolated public init() {}
    nonisolated public func makeBody(configuration: Configuration) -> some View {
        MainActor.assumeIsolated {
            Button(configuration)
                .buttonStyle(.plain)
                .padding(.horizontal, 7).padding(.vertical, 2)
                .background(RoundedRectangle(cornerRadius: 4).fill(Color.gray.opacity(0.15)))
        }
    }
}

@available(macOS 14.0, *)
extension PrimitiveButtonStyle where Self == AccessoryBarButtonStyle {
    @MainActor @preconcurrency public static var accessoryBar: AccessoryBarButtonStyle { .init() }
}

/// A forma padrão do efeito de vidro: uma cápsula.
@available(macOS 26.0, *)
public struct DefaultGlassEffectShape: Shape {
    public init() {}
    nonisolated public func path(in rect: CGRect) -> Path { Capsule().path(in: rect) }
}

// MARK: - arrasto da janela

/// Arrastar a view move a janela (pelo -[NSWindow performWindowDragWithEvent:] do AppKit do mOS).
@available(macOS 15.0, *)
public struct WindowDragGesture: Gesture {
    public struct Value: Equatable {
        public static func == (a: Value, b: Value) -> Bool { true }
    }
    nonisolated public init() {}
    nonisolated public var body: some Gesture<Value> {
        DragGesture(minimumDistance: 0).onChanged { _ in
            MainActor.assumeIsolated {
                if let ev = NSApplication.shared.currentEvent, let w = ev.window { w.performDrag(with: ev) }
            }
        }.map { _ in Value() }
    }
}

// MARK: - pinça

/// A pinça (o nome antigo do MagnifyGesture). O mOS não recebe eventos de pinça do trackpad: o gesto existe e não
/// dispara.
@available(macOS 10.15, *)
public struct MagnificationGesture: Gesture {
    public var minimumScaleDelta: CGFloat
    nonisolated public init(minimumScaleDelta: CGFloat = 0.01) { self.minimumScaleDelta = minimumScaleDelta }
    public typealias Value = CGFloat
    nonisolated public var body: some Gesture<CGFloat> {
        DragGesture(minimumDistance: .greatestFiniteMagnitude).map { _ in CGFloat(1) }
    }
}

// MARK: - botão de ajuda

/// O botão redondo com "?" do macOS.
@available(macOS 14.0, *)
@MainActor @preconcurrency public struct HelpLink: View {
    let acao: () -> Void
    @MainActor @preconcurrency public init(action: @escaping () -> Void) { acao = action }
    @MainActor @preconcurrency public init(destination: URL) {
        acao = { _ = NSWorkspace.shared.open(destination) }
    }
    @MainActor @preconcurrency public init(anchor: String) {
        acao = { NSHelpManager.shared.openHelpAnchor(anchor, inBook: nil) }
    }
    @MainActor @preconcurrency public init(anchor: String, book: String) {
        acao = { NSHelpManager.shared.openHelpAnchor(anchor, inBook: book) }
    }
    @MainActor @preconcurrency public var body: some View {
        Button(action: acao) {
            Text("?").font(.system(size: 12, weight: .semibold))
                .frame(width: 20, height: 20)
                .background(Circle().fill(Color.white))
                .overlay(Circle().stroke(Color.gray.opacity(0.5), lineWidth: 1))
        }
        .buttonStyle(.plain)
    }
}

// MARK: - lista agrupada com recuo

/// A lista agrupada com recuo do iOS; no macOS desenha como a lista com recuo.
@available(macOS 10.15, *)
public struct InsetGroupedListStyle: ListStyle {
    public init() {}
    public var _mosInfo: _MOSListStyleInfo { .init(inset: true, alternates: false) }
}
