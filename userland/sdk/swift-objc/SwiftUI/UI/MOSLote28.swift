// mOS: lote 28 do SwiftUI. As cenas imersivas remotas (um Mac que desenha um espaço 3D num Vision Pro) e o
// conteúdo de compositor delas, com os estilos de imersão. O mOS não tem aparelho remoto para receber o espaço: as
// cenas existem para o app compilar e se declarar, e o conteúdo nunca é desenhado.
public import Foundation
public import OpenSwiftUICore

// MARK: - conteúdo de compositor

@available(macOS 26.0, *)
@_typeEraser(AnyCompositorContent)
@MainActor
public protocol CompositorContent {
    associatedtype Body: CompositorContent
    @CompositorContentBuilder @MainActor var body: Self.Body { get }
    associatedtype _ViewRepresentation: View = _CompositorContentBodyAdaptor<Self>
    nonisolated var _viewRepresentation: Self._ViewRepresentation { get }
}

@available(macOS 26.0, *)
extension CompositorContent where Self._ViewRepresentation == _CompositorContentBodyAdaptor<Self> {
    nonisolated public var _viewRepresentation: _CompositorContentBodyAdaptor<Self> { _CompositorContentBodyAdaptor() }
}

@available(macOS 26.0, *)
extension Never: CompositorContent {
    public typealias _ViewRepresentation = EmptyView
    nonisolated public var _viewRepresentation: EmptyView { EmptyView() }
}

/// A view que representa um conteúdo de compositor numa árvore de views. Sem espaço 3D, ela não desenha nada.
@available(macOS 26.0, *)
@MainActor @preconcurrency
public struct _CompositorContentBodyAdaptor<C>: View where C: CompositorContent {
    public var body: some View { EmptyView() }
}

@available(macOS 26.0, *)
public struct AnyCompositorContent: CompositorContent {
    internal let base: Any
    nonisolated public init<T>(_ content: T) where T: CompositorContent { base = content }
    nonisolated public init<T>(erasing: T) where T: CompositorContent { self.init(erasing) }
    nonisolated public var _viewRepresentation: AnyView { AnyView(EmptyView()) }
    public typealias Body = Never
    public typealias _ViewRepresentation = AnyView
    public var body: Never { return Swift.fatalError() }
}

@available(macOS 26.0, *)
public struct _LimitedAvailabilityCompositorContent: CompositorContent {
    @usableFromInline internal var storage: AnyCompositorContent
    nonisolated internal init<C>(_ content: C) where C: CompositorContent { storage = AnyCompositorContent(content) }
    nonisolated public var body: some CompositorContent { storage }
    public typealias _ViewRepresentation = _CompositorContentBodyAdaptor<_LimitedAvailabilityCompositorContent>
}

@available(macOS 26.0, *)
@resultBuilder
public struct CompositorContentBuilder {
    public struct Content<C> where C: CompositorContent {
        internal let conteudo: C
    }
    @inlinable public static func buildBlock<C>(_ content: C) -> C where C: CompositorContent { content }
    @inlinable public static func buildExpression<C>(_ content: C) -> C where C: CompositorContent { content }
    public static func buildLimitedAvailability(_ content: some CompositorContent) -> _LimitedAvailabilityCompositorContent {
        _LimitedAvailabilityCompositorContent(content)
    }
}

@available(macOS 26.0, *)
extension CompositorContentBuilder.Content: CompositorContent {
    public typealias _ViewRepresentation = _CompositorContentBodyAdaptor<CompositorContentBuilder.Content<C>>
    public var body: Never { return Swift.fatalError() }
}

@available(macOS 26.0, *)
extension CompositorContentBuilder.Content: ImmersiveSpaceContent {}

// Os modificadores de conteúdo de compositor. Sem espaço 3D, nenhum muda nada, e as ações nunca são chamadas.
@available(macOS 26.0, *)
extension CompositorContent {
    nonisolated public func preferredSurroundingsEffect(_ effect: SurroundingsEffect?) -> some CompositorContent { self }
    nonisolated public func onImmersionChange(initial: Bool = true,
        _ action: @escaping (_ oldValue: ImmersionChangeContext, _ newValue: ImmersionChangeContext) -> Void) -> some CompositorContent { self }
    nonisolated public func persistentSystemOverlays(_ visibility: Visibility) -> some CompositorContent { self }
    nonisolated public func upperLimbVisibility(_ preferredVisibility: Visibility) -> some CompositorContent { self }
    nonisolated public func onAppear(perform action: (() -> Void)? = nil) -> some CompositorContent { self }
    nonisolated public func onDisappear(perform action: (() -> Void)? = nil) -> some CompositorContent { self }
    nonisolated public func contentCaptureProtected(_ isActive: Bool = true) -> some CompositorContent { self }
    nonisolated public func onWorldRecenter(action: @escaping @MainActor (_ event: WorldRecenterPhase) -> Void) -> some CompositorContent { self }
    nonisolated public func onWorldRecenter(action: @escaping @MainActor () -> Void) -> some CompositorContent { self }
    nonisolated public func onChange<V>(of value: V, initial: Bool = false,
        _ action: @escaping (_ oldValue: V, _ newValue: V) -> Void) -> some CompositorContent where V: Equatable { self }
    nonisolated public func onChange<V>(of value: V, initial: Bool = false,
        _ action: @escaping () -> Void) -> some CompositorContent where V: Equatable { self }
}

// MARK: - conteúdo de espaço imersivo

@available(macOS 26.0, *)
@preconcurrency @MainActor
public protocol ImmersiveSpaceContent {
    associatedtype Body: ImmersiveSpaceContent
    @ImmersiveSpaceContentBuilder @MainActor @preconcurrency var body: Self.Body { get }
}

@available(macOS 26.0, *)
extension Never: ImmersiveSpaceContent {}

@available(macOS 26.0, *)
@resultBuilder
public struct ImmersiveSpaceContentBuilder {
    public static func buildBlock<Content>(_ content: Content) -> Content where Content: ImmersiveSpaceContent { content }
}

// MARK: - estilos de imersão

@available(macOS 26.0, *)
public protocol ImmersionStyle {}

@available(macOS 26.0, *)
public struct AutomaticImmersionStyle: ImmersionStyle { public init() {} }

@available(macOS 26.0, *)
public struct FullImmersionStyle: ImmersionStyle { public init() {} }

@available(macOS 26.0, *)
public struct ProgressiveImmersionAspectRatio: Equatable, Sendable {
    internal let tipo: Int
    public static var automatic: ProgressiveImmersionAspectRatio { .init(tipo: 0) }
    public static var landscape: ProgressiveImmersionAspectRatio { .init(tipo: 1) }
    public static var portrait: ProgressiveImmersionAspectRatio { .init(tipo: 2) }
}

@available(macOS 26.0, *)
public struct ProgressiveImmersionStyle: ImmersionStyle {
    public let aspectRatio: ProgressiveImmersionAspectRatio
    public let minimumImmersionAmount: Double?
    public let maximumImmersionAmount: Double?
    public let initialImmersionAmount: Double?

    internal init(min: Double?, max: Double?, initial: Double?, aspectRatio: ProgressiveImmersionAspectRatio = .automatic) {
        minimumImmersionAmount = min
        maximumImmersionAmount = max
        initialImmersionAmount = initial
        self.aspectRatio = aspectRatio
    }
    public init(immersion: PartialRangeFrom<Double>, initialAmount: Double? = nil) {
        self.init(min: immersion.lowerBound, max: nil, initial: initialAmount)
    }
    public init(immersion: PartialRangeThrough<Double>, initialAmount: Double? = nil) {
        self.init(min: nil, max: immersion.upperBound, initial: initialAmount)
    }
    public init(immersion: ClosedRange<Double>, initialAmount: Double? = nil) {
        self.init(min: immersion.lowerBound, max: immersion.upperBound, initial: initialAmount)
    }
    public init() { self.init(min: nil, max: nil, initial: nil) }
}

@available(macOS 26.0, *)
extension ImmersionStyle where Self == AutomaticImmersionStyle {
    public static var automatic: AutomaticImmersionStyle { .init() }
}

@available(macOS 26.0, *)
extension ImmersionStyle where Self == FullImmersionStyle {
    public static var full: FullImmersionStyle { .init() }
}

@available(macOS 26.0, *)
extension ImmersionStyle where Self == ProgressiveImmersionStyle {
    public static func progressive(_ immersionRange: PartialRangeFrom<Double>, initialAmount: Double? = nil,
                                   aspectRatio: ProgressiveImmersionAspectRatio?) -> ProgressiveImmersionStyle {
        .init(min: immersionRange.lowerBound, max: nil, initial: initialAmount, aspectRatio: aspectRatio ?? .automatic)
    }
    public static func progressive(_ immersionRange: PartialRangeThrough<Double>, initialAmount: Double? = nil,
                                   aspectRatio: ProgressiveImmersionAspectRatio?) -> ProgressiveImmersionStyle {
        .init(min: nil, max: immersionRange.upperBound, initial: initialAmount, aspectRatio: aspectRatio ?? .automatic)
    }
    public static func progressive(_ immersionRange: ClosedRange<Double>, initialAmount: Double? = nil,
                                   aspectRatio: ProgressiveImmersionAspectRatio?) -> ProgressiveImmersionStyle {
        .init(min: immersionRange.lowerBound, max: immersionRange.upperBound, initial: initialAmount,
              aspectRatio: aspectRatio ?? .automatic)
    }
    public static func progressive(aspectRatio: ProgressiveImmersionAspectRatio) -> ProgressiveImmersionStyle {
        .init(min: nil, max: nil, initial: nil, aspectRatio: aspectRatio)
    }
    public static func progressive(_ immersionRange: PartialRangeFrom<Double>, initialAmount: Double? = nil) -> ProgressiveImmersionStyle {
        .init(immersion: immersionRange, initialAmount: initialAmount)
    }
    public static func progressive(_ immersionRange: PartialRangeThrough<Double>, initialAmount: Double? = nil) -> ProgressiveImmersionStyle {
        .init(immersion: immersionRange, initialAmount: initialAmount)
    }
    public static func progressive(_ immersionRange: ClosedRange<Double>, initialAmount: Double? = nil) -> ProgressiveImmersionStyle {
        .init(immersion: immersionRange, initialAmount: initialAmount)
    }
    public static var progressive: ProgressiveImmersionStyle { .init() }
}

/// O quanto o espaço imersivo cobre a vista, quando ela muda.
@available(macOS 26.0, *)
public struct ImmersionChangeContext: Sendable {
    public let amount: Double?
}

// MARK: - espaço imersivo remoto

@available(macOS 26.0, *)
public struct RemoteImmersiveSpace<Content, Data>: Scene
where Content: ImmersiveSpaceContent, Data: Codable & Hashable {
    internal let id: String?

    public var body: some Scene { _EmptyScene() }

    public init<C>(@CompositorContentBuilder content: @escaping () -> C)
    where Content == CompositorContentBuilder.Content<C>, Data == Never, C: CompositorContent { id = nil }

    public init<C>(id: String, @CompositorContentBuilder content: @escaping () -> C)
    where Content == CompositorContentBuilder.Content<C>, Data == Never, C: CompositorContent { self.id = id }

    public init<C>(id: String, for type: Data.Type, @CompositorContentBuilder content: @escaping (Binding<Data?>) -> C)
    where Content == CompositorContentBuilder.Content<C>, C: CompositorContent { self.id = id }

    public init<C>(for type: Data.Type, @CompositorContentBuilder content: @escaping (Binding<Data?>) -> C)
    where Content == CompositorContentBuilder.Content<C>, C: CompositorContent { id = nil }

    public init<C>(id: String, for type: Data.Type = Data.self, @CompositorContentBuilder content: @escaping (Binding<Data>) -> C,
                   defaultValue: @escaping () -> Data)
    where Content == CompositorContentBuilder.Content<C>, C: CompositorContent { self.id = id }

    public init<C>(for type: Data.Type = Data.self, @CompositorContentBuilder content: @escaping (Binding<Data>) -> C,
                   defaultValue: @escaping () -> Data)
    where Content == CompositorContentBuilder.Content<C>, C: CompositorContent { id = nil }
}

@available(macOS 26.0, *)
extension Scene {
    nonisolated public func immersionStyle(selection: Binding<any ImmersionStyle>, in styles: any ImmersionStyle...) -> some Scene {
        self
    }
}
