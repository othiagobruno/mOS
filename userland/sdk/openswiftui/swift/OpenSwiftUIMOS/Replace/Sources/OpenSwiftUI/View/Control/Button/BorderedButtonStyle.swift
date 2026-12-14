//
//  BorderedButtonStyle.swift
//  OpenSwiftUI
//
//  Audited for 6.5.4
//  Status: Complete

public import OpenSwiftUICore

// MARK: - PrimitiveButtonStyle + BorderedButtonStyle

@available(OpenSwiftUI_v3_0, *)
extension PrimitiveButtonStyle where Self == BorderedButtonStyle {
    /// A button style that applies standard border artwork based on the
    /// button's context.
    ///
    /// To apply this style to a button, or to a view that contains buttons, use
    /// the ``View/buttonStyle(_:)`` modifier.
    @_alwaysEmitIntoClient
    @MainActor
    @preconcurrency
    public static var bordered: BorderedButtonStyle {
        .init()
    }
}

// MARK: - BorderedButtonStyle

/// A button style that applies standard border artwork based on the button's
/// context.
///
/// You can also use ``PrimitiveButtonStyle/bordered`` to construct this style.
@available(OpenSwiftUI_v3_0, *)
public struct BorderedButtonStyle: PrimitiveButtonStyle {
    let tint: Color?
    let isProminent: Bool

    /// Creates a bordered button style.
    nonisolated public init() {
        tint = nil
        isProminent = false
    }

    /// Creates a bordered button style with a tint color.
    @available(watchOS, deprecated: 100000.0, message: "Use ``View/tint(_)`` instead.")
    @available(iOS, unavailable)
    @available(macOS, unavailable)
    @available(tvOS, unavailable)
    @available(visionOS, unavailable)
    nonisolated public init(tint: Color) {
        self.tint = tint
        self.isProminent = false
    }

    public func makeBody(configuration: Configuration) -> some View {
        #if canImport(Darwin)
        Button(configuration)
            #if os(iOS) || os(visionOS)
            .modifier(StaticIf(
                idiom: .clarityUI,
                then: ButtonStyleContainerModifier(style: PlatterButtonStyle(isProminent: isProminent)),
                else: EmptyModifier()
            ))
            #endif
            .modifier(StaticIf(
                idiom: .widget,
                then: ButtonStyleContainerModifier(style: WidgetBorderedButtonStyle()),
                else: EmptyModifier()
            ))
            #if os(macOS)
            .buttonStyle(BorderedButtonStyle_CarMac(tint: tint, isProminent: isProminent))
            #else
            .modifier(StaticIf(
                idiom: .carPlay,
                then: PrimitiveButtonStyleContainerModifier(
                    style: BorderedButtonStyle_CarMac(tint: tint, isProminent: isProminent)
                ),
                else: EmptyModifier()
            ))
            .buttonStyle(BorderedButtonStyle_Phone(tint: tint, isProminent: isProminent))
            #endif
            .input(ButtonContainerIsBorderedInput.self)
        #else
        // mOS: sem botão de plataforma; a borda é desenhada com formas do próprio OpenSwiftUI.
        Button(configuration)
            .buttonStyle(MOSBorderedButtonStyleBase(tint: tint, isProminent: isProminent))
            .input(ButtonContainerIsBorderedInput.self)
        #endif
    }
}

@available(*, unavailable)
extension BorderedButtonStyle: Sendable {}

#if !canImport(Darwin)
// MARK: - MOSBorderedButtonStyleBase

/// mOS: botão com borda no visual do macOS 27, só com formas, com as medidas do tamanho regular: 24 pt de altura,
/// 16 pt de margem lateral e cantos de raio 6.
/// - padrão: fundo do rótulo primário a 8% (16% pressionado, 4% desabilitado), texto primário;
/// - tingido (`.tint` ou papel destrutivo, sem proeminência): fundo na cor a 20%, texto na cor;
/// - proeminente: fundo na cor de destaque (vermelho no papel destrutivo), texto branco; desabilitado, fundo a 40% e
///   texto a 50%.
/// Usado por `.bordered`, `.borderedProminent` e pelo estilo padrão.
struct MOSBorderedButtonStyleBase: ButtonStyle {
    var tint: Color?
    var isProminent: Bool

    @Environment(\.isEnabled)
    private var isEnabled: Bool

    @Environment(\.tintColor)
    private var controlTint: Color?

    @Environment(\.colorScheme)
    private var esquema: ColorScheme

    // azul e vermelho do sistema no macOS 27: claro #0088FF e #FF383C, escuro #0091FF e #FF4245
    static let azul = Color(red: 0, green: 0x88 / 255.0, blue: 1)
    static let vermelho = Color(red: 1, green: 0x38 / 255.0, blue: 0x3C / 255.0)
    static let azulEscuro = Color(red: 0, green: 0x91 / 255.0, blue: 1)
    static let vermelhoEscuro = Color(red: 1, green: 0x42 / 255.0, blue: 0x45 / 255.0)

    func makeBody(configuration: Configuration) -> some View {
        let isDestructive = configuration.role == .destructive
        let escuro = esquema == .dark
        let cor: Color? = isDestructive ? (escuro ? Self.vermelhoEscuro : Self.vermelho) : (tint ?? controlTint)
        let pressionado = configuration.isPressed
        let fundo: Color
        let texto: Color
        if isProminent {
            let base = cor ?? (escuro ? Self.azulEscuro : Self.azul)
            fundo = isEnabled ? base : base.opacity(0.4)
            texto = isEnabled ? .white : Color.white.opacity(0.5)
        } else if let cor {
            fundo = cor.opacity(isEnabled ? (pressionado ? 0.3 : 0.2) : 0.1)
            texto = isEnabled ? cor : cor.opacity(0.4)
        } else {
            fundo = Color.primary.opacity(isEnabled ? (pressionado ? 0.16 : 0.08) : 0.04)
            texto = isEnabled ? Color.primary.opacity(0.85) : Color.primary.opacity(0.25)
        }
        let forma = RoundedRectangle(cornerRadius: 6, style: .continuous)
        // como o NSButton do macOS, o botão tem a largura do rótulo e não encolhe numa pilha (sem isso o HStack
        // repartia a largura em partes iguais e cortava os rótulos dos primeiros botões)
        return configuration.label
            .fixedSize(horizontal: true, vertical: false)
            .foregroundColor(texto)
            .padding(.horizontal, 16)
            .padding(.vertical, 4)
            .background(forma.fill(fundo))
            .overlay(forma.fill(Color.black.opacity(isProminent && pressionado ? 0.15 : 0)))
            .contentShape(forma)
    }
}
#endif
