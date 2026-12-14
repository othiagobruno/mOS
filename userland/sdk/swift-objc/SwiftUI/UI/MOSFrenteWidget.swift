// mOS — a família Widget do SwiftUI (Widget, WidgetBundle, ControlWidget e os construtores). O mOS não tem a central de
// widgets nem a Central de Controle: os protocolos e tipos existem para que o app que declara widgets carregue e rode a
// parte de janelas. O WidgetConfiguration fica no UI/Abi/MOSAbiFatia6.swift.
public import OpenSwiftUICore

/// Uma configuração de widget vazia: o corpo dos widgets compostos no mOS, que não desenha widgets.
@available(macOS 11.0, *)
public struct _MOSWidgetConfiguracaoVazia: WidgetConfiguration {
    nonisolated public init() {}
    @MainActor @preconcurrency public var body: Never { fatalError("mOS: widget sem central de widgets") }
}

/// A configuração e o conteúdo de um widget.
@available(macOS 11.0, *)
@preconcurrency @MainActor public protocol Widget {
    associatedtype Body: WidgetConfiguration
    @MainActor @preconcurrency init()
    @MainActor @preconcurrency var body: Self.Body { get }
}

/// Um conjunto de widgets do mesmo app.
@available(macOS 11.0, *)
@preconcurrency @MainActor public protocol WidgetBundle {
    associatedtype Body: Widget
    @MainActor @preconcurrency init()
    @WidgetBundleBuilder @MainActor @preconcurrency var body: Self.Body { get }
}

/// Vários widgets juntos, como o construtor os entrega.
@available(macOS 11.0, *)
@usableFromInline @MainActor @preconcurrency struct TupleWidget<T>: Widget {
    @usableFromInline var value: T?
    @usableFromInline @MainActor @preconcurrency init() { value = nil }
    @usableFromInline @MainActor @preconcurrency init(_ value: T) { self.value = value }
    @usableFromInline @MainActor @preconcurrency var body: some WidgetConfiguration { _MOSWidgetConfiguracaoVazia() }
}

@available(macOS 11.0, *)
@resultBuilder public struct WidgetBundleBuilder {
    @inlinable public static func buildExpression<Content>(_ content: Content) -> Content where Content: Widget { content }
    @MainActor public static func buildBlock() -> some Widget { TupleWidget<()>(()) }
    @MainActor public static func buildBlock<Content>(_ content: Content) -> some Widget where Content: Widget { content }
    @available(macOS 14.0, *)
    @_disfavoredOverload @MainActor @inlinable
    public static func buildBlock<each C>(_ c: repeat each C) -> some Widget where repeat each C: Widget {
        TupleWidget((repeat each c))
    }
}

/// A configuração de um controle da Central de Controle.
@available(macOS 26.0, *)
@preconcurrency @MainActor public protocol ControlWidgetConfiguration {
    associatedtype Body: ControlWidgetConfiguration
    @ControlWidgetConfigurationBuilder @MainActor @preconcurrency var body: Self.Body { get }
}

@available(macOS 26.0, *)
extension Never: ControlWidgetConfiguration {}

@available(macOS 26.0, *)
@resultBuilder public struct ControlWidgetConfigurationBuilder {
    @inlinable public static func buildExpression<Content>(_ content: Content) -> Content where Content: ControlWidgetConfiguration {
        content
    }
    @inlinable public static func buildBlock<Content>(_ content: Content) -> Content where Content: ControlWidgetConfiguration {
        content
    }
}

/// Um controle da Central de Controle.
@available(macOS 26.0, *)
@preconcurrency @MainActor public protocol ControlWidget {
    @MainActor @preconcurrency init()
    associatedtype Body: ControlWidgetConfiguration
    @ControlWidgetConfigurationBuilder @MainActor @preconcurrency var body: Self.Body { get }
}

/// Um controle visto como widget, para entrar num WidgetBundle.
@available(macOS 26.0, *)
public struct _ControlWidgetAdaptor<Base>: Widget where Base: ControlWidget {
    let base: Base?
    nonisolated public init() { base = nil }
    nonisolated public init(_ base: Base) { self.base = base }
    nonisolated public var body: some WidgetConfiguration { _MOSWidgetConfiguracaoVazia() }
}
