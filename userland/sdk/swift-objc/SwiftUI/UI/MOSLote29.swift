// mOS: lote 29 do SwiftUI. As peças internas da família Widget que o código @inlinable do SDK usa (configuração de
// disponibilidade limitada, tupla de configurações), as configurações vazias e os modelos de controle. O mOS não tem
// a central de widgets nem a Central de Controle: nada disto é desenhado.
public import OpenSwiftUICore

@available(macOS 11.0, *)
public struct _WidgetInputs {}

@available(macOS 11.0, *)
public struct _WidgetOutputs {}

// MARK: - configurações

@available(macOS 11.0, *)
@frozen
public struct EmptyWidgetConfiguration: WidgetConfiguration, Sendable {
    @inlinable nonisolated public init() {}
    public var body: Never { return Swift.fatalError() }
    public static func _makeWidgetConfiguration(widget: _GraphValue<EmptyWidgetConfiguration>,
                                                inputs: _WidgetInputs) -> _WidgetOutputs { _WidgetOutputs() }
}

@available(macOS 11.0, *)
@usableFromInline
@MainActor @preconcurrency
internal struct TupleWidgetConfiguration<T>: WidgetConfiguration {
    @usableFromInline internal var value: T
    @usableFromInline internal init(_ value: T) { self.value = value }
    @usableFromInline internal var body: Never { return Swift.fatalError() }
    @usableFromInline
    nonisolated internal static func _makeWidgetConfiguration(widget: _GraphValue<TupleWidgetConfiguration<T>>,
                                                              inputs: _WidgetInputs) -> _WidgetOutputs { _WidgetOutputs() }
}

/// A caixa que guarda uma configuração de tipo apagado.
@available(macOS 13.0, *)
@usableFromInline
internal class LimitedAvailabilityConfigurationBase {
    @usableFromInline init() {}
}

@available(macOS 13.0, *)
private final class _MOSCaixaConfiguracao<W: WidgetConfiguration>: LimitedAvailabilityConfigurationBase {
    let configuracao: W
    init(_ c: W) { configuracao = c }
}

@available(macOS 13.0, *)
@frozen @MainActor @preconcurrency
public struct LimitedAvailabilityConfiguration: WidgetConfiguration {
    @usableFromInline internal var storage: LimitedAvailabilityConfigurationBase
    internal init<W>(_ configuration: W) where W: WidgetConfiguration {
        storage = _MOSCaixaConfiguracao(configuration)
    }
    public var body: Never { return Swift.fatalError() }
    nonisolated public static func _makeWidgetConfiguration(widget: _GraphValue<LimitedAvailabilityConfiguration>,
                                                            inputs: _WidgetInputs) -> _WidgetOutputs { _WidgetOutputs() }
}

/// Um widget declarado dentro de `if #available`.
@available(macOS 13.0, *)
@usableFromInline
@frozen @MainActor @preconcurrency
internal struct LimitedAvailabilityWidget: Widget {
    @usableFromInline internal var configuration: LimitedAvailabilityConfiguration
    public init() { configuration = LimitedAvailabilityConfiguration(EmptyWidgetConfiguration()) }
    @usableFromInline internal init<W>(_ widget: W) where W: Widget {
        configuration = LimitedAvailabilityConfiguration(widget.body)
    }
    public var body: some WidgetConfiguration { configuration }
}

@available(macOS 13.0, *)
extension WidgetBundleBuilder {
    @MainActor
    public static func buildLimitedAvailability(_ widget: some Widget) -> some Widget {
        LimitedAvailabilityWidget(widget)
    }
}

@available(macOS 26.0, *)
@frozen @MainActor @preconcurrency
public struct EmptyControlWidgetConfiguration: ControlWidgetConfiguration {
    @inlinable public init() {}
    public var body: Never { return Swift.fatalError() }
    public static func _makeWidgetControlConfiguration(control: _GraphValue<EmptyControlWidgetConfiguration>,
                                                       inputs: _WidgetInputs) -> _WidgetOutputs { _WidgetOutputs() }
}

// MARK: - modelos de controle

@available(macOS 26.0, *)
@preconcurrency @MainActor
public protocol ControlWidgetTemplate {
    associatedtype Body: ControlWidgetTemplate
    @ControlWidgetTemplateBuilder @MainActor @preconcurrency var body: Self.Body { get }
    @MainActor @preconcurrency static var _controlType: any Any.Type { get }
    @MainActor @preconcurrency static func _makeControlWidgetTemplate(control: _GraphValue<Self>, inputs: _WidgetInputs) -> _WidgetOutputs
}

@available(macOS 26.0, *)
extension ControlWidgetTemplate {
    public static var _controlType: any Any.Type { Self.self }
    public static func _makeControlWidgetTemplate(control: _GraphValue<Self>, inputs: _WidgetInputs) -> _WidgetOutputs {
        _WidgetOutputs()
    }
}

@available(macOS 26.0, *)
extension Never: ControlWidgetTemplate {}

@available(macOS 26.0, *)
@frozen @MainActor @preconcurrency
public struct EmptyControlWidgetTemplate {
    public init() {}
    public static var _controlType: any Any.Type { EmptyControlWidgetTemplate.self }
    public static func _makeControlWidgetTemplate(control: _GraphValue<EmptyControlWidgetTemplate>,
                                                  inputs: _WidgetInputs) -> _WidgetOutputs { _WidgetOutputs() }
}

@available(macOS 26.0, *)
extension EmptyControlWidgetTemplate: ControlWidgetTemplate {
    public var body: Never { return Swift.fatalError() }
}

@available(macOS 26.0, *)
@resultBuilder
public struct ControlWidgetTemplateBuilder {
    @inlinable public static func buildExpression<Content>(_ content: Content) -> Content where Content: ControlWidgetTemplate {
        content
    }
    @inlinable public static func buildBlock<Content>(_ content: Content) -> some ControlWidgetTemplate where Content: ControlWidgetTemplate {
        content
    }
}
