// mOS — TextFieldStyle, os estilos de campo de texto do macOS e onSubmit(of:) do SwiftUI.framework, com as
// assinaturas da Apple (o upstream não os tem). O estilo vai pelo ambiente; o TextField do mOS
// (Replace/.../TextField.swift) o lê no body e chama `_body(configuration:)` com um TextField de
// rótulo `_TextFieldStyleLabel` já marcado como estilizado (o estilo pode devolver a própria configuração sem laço).
// As ações de onSubmit também vão pelo ambiente: o campo focado as roda ao Return, com o gatilho dele (.text no
// TextField, .search no campo do searchable).
public import Foundation
public import OpenSwiftUICore

// MARK: - TextFieldStyle

/// A aparência e a interação de um campo de texto.
@available(macOS 10.15, *)
public protocol TextFieldStyle {
    associatedtype _Body: View
    @ViewBuilder func _body(configuration: TextField<Self._Label>) -> Self._Body
    typealias _Label = _TextFieldStyleLabel
}

/// O rótulo do campo que um TextFieldStyle recebe na configuração.
@available(macOS 10.15, *)
public struct _TextFieldStyleLabel: View {
    var base: AnyView
    init(base: AnyView) { self.base = base }
    public var body: some View { base }
}

/// Estilo apagado: aplica a um TextField e o devolve num AnyView (o ambiente guarda um só tipo).
struct _MOSAnyTextFieldStyle {
    let make: (TextField<_TextFieldStyleLabel>) -> AnyView
    init<S: TextFieldStyle>(_ style: S) { make = { AnyView(style._body(configuration: $0)) } }
}

private struct MOSTextFieldStyleKey: EnvironmentKey {
    static var defaultValue: _MOSAnyTextFieldStyle? { nil }
}

extension EnvironmentValues {
    var _mosTextFieldStyle: _MOSAnyTextFieldStyle? {
        get { self[MOSTextFieldStyleKey.self] }
        set { self[MOSTextFieldStyleKey.self] = newValue }
    }
}

@available(macOS 10.15, *)
extension View {
    /// Define o estilo dos campos de texto dentro desta view.
    public func textFieldStyle<S>(_ style: S) -> some View where S: TextFieldStyle {
        environment(\._mosTextFieldStyle, _MOSAnyTextFieldStyle(style))
    }
}

// MARK: - estilos do macOS

/// O estilo padrão da plataforma (no macOS, a caixa com borda).
@available(macOS 10.15, *)
public struct DefaultTextFieldStyle: TextFieldStyle {
    public init() {}
    /// O tipo do corpo tem nome, como no SDK (`DefaultTextFieldStyle._Body`).
    public func _body(configuration: TextField<_Label>) -> _Body { _Body(configuration: configuration) }

    @MainActor @preconcurrency public struct _Body: View {
        let configuration: TextField<DefaultTextFieldStyle._Label>
        @MainActor @preconcurrency public var body: some View { configuration._mosStyledField(plain: false) }
    }
}

/// Campo sem borda nem fundo: só o texto.
@available(macOS 10.15, *)
public struct PlainTextFieldStyle: TextFieldStyle {
    public init() {}
    public func _body(configuration: TextField<_Label>) -> some View { configuration._mosStyledField(plain: true) }
}

/// Campo com borda arredondada.
@available(macOS 10.15, *)
public struct RoundedBorderTextFieldStyle: TextFieldStyle {
    public init() {}
    public func _body(configuration: TextField<_Label>) -> some View { configuration._mosStyledField(plain: false) }
}

/// Campo com borda reta (no mOS, o mesmo desenho do padrão).
@available(macOS 10.15, *)
public struct SquareBorderTextFieldStyle: TextFieldStyle {
    public init() {}
    public func _body(configuration: TextField<_Label>) -> some View { configuration._mosStyledField(plain: false) }
}

@available(macOS 10.15, *)
extension TextFieldStyle where Self == DefaultTextFieldStyle {
    public static var automatic: DefaultTextFieldStyle { .init() }
}
@available(macOS 10.15, *)
extension TextFieldStyle where Self == PlainTextFieldStyle {
    public static var plain: PlainTextFieldStyle { .init() }
}
@available(macOS 10.15, *)
extension TextFieldStyle where Self == RoundedBorderTextFieldStyle {
    public static var roundedBorder: RoundedBorderTextFieldStyle { .init() }
}
@available(macOS 10.15, *)
extension TextFieldStyle where Self == SquareBorderTextFieldStyle {
    public static var squareBorder: SquareBorderTextFieldStyle { .init() }
}

// MARK: - onSubmit

/// Os tipos de envio que disparam uma ação de onSubmit.
@available(macOS 12.0, *)
public struct SubmitTriggers: OptionSet, Sendable {
    public typealias RawValue = Int
    public let rawValue: SubmitTriggers.RawValue
    public init(rawValue: SubmitTriggers.RawValue) { self.rawValue = rawValue }
    /// Envio de um campo de texto (TextField, SecureField).
    public static let text = SubmitTriggers(rawValue: 1 << 0)
    /// Envio de um campo de busca (searchable).
    public static let search = SubmitTriggers(rawValue: 1 << 1)
}

/// As ações de onSubmit em vigor num ponto da hierarquia (da mais externa para a mais interna).
struct _MOSSubmitActions {
    var entries: [(triggers: SubmitTriggers, action: () -> Void)] = []

    /// Roda as ações que respondem ao gatilho, da mais interna para a mais externa.
    func run(_ trigger: SubmitTriggers) {
        for entry in entries.reversed() where entry.triggers.contains(trigger) {
            entry.action()
        }
    }
}

private struct MOSSubmitActionsKey: EnvironmentKey {
    static var defaultValue: _MOSSubmitActions { .init() }
}
private struct MOSSubmitTriggerKey: EnvironmentKey {
    static var defaultValue: SubmitTriggers { .text }
}

extension EnvironmentValues {
    var _mosSubmitActions: _MOSSubmitActions {
        get { self[MOSSubmitActionsKey.self] }
        set { self[MOSSubmitActionsKey.self] = newValue }
    }
    /// O gatilho que os campos desta hierarquia mandam ao Return (.search dentro do campo do searchable).
    var _mosSubmitTrigger: SubmitTriggers {
        get { self[MOSSubmitTriggerKey.self] }
        set { self[MOSSubmitTriggerKey.self] = newValue }
    }
}

@available(macOS 12.0, *)
extension View {
    /// Roda `action` quando um campo dentro desta view é enviado (Return) com um dos gatilhos.
    public func onSubmit(of triggers: SubmitTriggers = .text, _ action: @escaping () -> Void) -> some View {
        transformEnvironment(\._mosSubmitActions) { $0.entries.append((triggers: triggers, action: action)) }
    }
}
