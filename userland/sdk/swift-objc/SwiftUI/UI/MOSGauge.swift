// mOS — Gauge do SwiftUI.framework (macOS 13+): a view, o protocolo GaugeStyle, a configuração com os rótulos e os
// estilos públicos (automatic, linearCapacity, accessoryLinear, accessoryLinearCapacity, accessoryCircular,
// accessoryCircularCapacity e os de relógio circular/linear com tint). O upstream OpenSwiftUI não tem Gauge.
// Assinaturas copiadas do SwiftUI.swiftinterface (é o que decide o nome mangled). Desenho original: barra em cápsula,
// trilho com marcador e anel aberto ou fechado, com a cor de destaque.
public import Foundation
public import OpenSwiftUICore

// MARK: - estilo

/// Aparência de um Gauge.
@available(macOS 13.0, *)
@preconcurrency @MainActor public protocol GaugeStyle {
    associatedtype Body: View
    @ViewBuilder @MainActor @preconcurrency func makeBody(configuration: Self.Configuration) -> Self.Body
    typealias Configuration = GaugeStyleConfiguration
}

/// O que um GaugeStyle recebe: o valor (0 a 1) e os rótulos do Gauge.
@available(macOS 13.0, *)
public struct GaugeStyleConfiguration {
    @MainActor @preconcurrency public struct Label: View {
        var base: AnyView
        public var body: some View { base }
    }
    @MainActor @preconcurrency public struct CurrentValueLabel: View {
        var base: AnyView
        public var body: some View { base }
    }
    @MainActor @preconcurrency public struct MinimumValueLabel: View {
        var base: AnyView
        public var body: some View { base }
    }
    @MainActor @preconcurrency public struct MaximumValueLabel: View {
        var base: AnyView
        public var body: some View { base }
    }
    @MainActor @preconcurrency public struct MarkedValueLabel: View {
        var base: AnyView
        public var body: some View { base }
    }

    /// valor atual, já normalizado para 0...1
    public var value: Double
    public var label: GaugeStyleConfiguration.Label
    public var currentValueLabel: GaugeStyleConfiguration.CurrentValueLabel?
    public var minimumValueLabel: GaugeStyleConfiguration.MinimumValueLabel?
    public var maximumValueLabel: GaugeStyleConfiguration.MaximumValueLabel?
    /// rótulos marcados (mOS: desenhados abaixo da barra, na ordem)
    var markedValueLabels: AnyView?
}

/// Estilo de Gauge no ambiente, apagado do tipo (mOS).
struct _MOSAnyGaugeStyle {
    var makeBody: (GaugeStyleConfiguration) -> AnyView
}

private struct _MOSGaugeStyleKey: EnvironmentKey {
    static var defaultValue: _MOSAnyGaugeStyle? { nil }
}

extension EnvironmentValues {
    var _mosGaugeStyle: _MOSAnyGaugeStyle? {
        get { self[_MOSGaugeStyleKey.self] }
        set { self[_MOSGaugeStyleKey.self] = newValue }
    }
}

@available(macOS 13.0, *)
extension View {
    /// Estilo dos Gauges desta hierarquia.
    nonisolated public func gaugeStyle<S>(_ style: S) -> some View where S: GaugeStyle {
        environment(\._mosGaugeStyle, _MOSAnyGaugeStyle { AnyView(style.makeBody(configuration: $0)) })
    }
}

// MARK: - Gauge

/// Mostra um valor dentro de um intervalo.
@available(macOS 13.0, *)
public struct Gauge<Label, CurrentValueLabel, BoundsLabel, MarkedValueLabels>: View
    where Label: View, CurrentValueLabel: View, BoundsLabel: View, MarkedValueLabels: View {
    var fraction: Double
    var label: Label
    var currentValueLabel: CurrentValueLabel?
    var minimumValueLabel: BoundsLabel?
    var maximumValueLabel: BoundsLabel?
    var markedValueLabels: MarkedValueLabels?

    @Environment(\._mosGaugeStyle) private var style

    init<V: BinaryFloatingPoint>(value: V, bounds: ClosedRange<V>, label: Label, current: CurrentValueLabel?, minimum: BoundsLabel?,
                                 maximum: BoundsLabel?, marked: MarkedValueLabels?) {
        let span = bounds.upperBound - bounds.lowerBound
        let f = span > 0 ? Double((value - bounds.lowerBound) / span) : 0
        fraction = f.isNaN ? 0 : Swift.min(Swift.max(f, 0), 1)
        self.label = label
        currentValueLabel = current
        minimumValueLabel = minimum
        maximumValueLabel = maximum
        markedValueLabels = marked
    }

    public init<V>(value: V, in bounds: ClosedRange<V> = 0...1, @ViewBuilder label: () -> Label)
        where CurrentValueLabel == EmptyView, BoundsLabel == EmptyView, MarkedValueLabels == EmptyView, V: BinaryFloatingPoint {
        self.init(value: value, bounds: bounds, label: label(), current: nil, minimum: nil, maximum: nil, marked: nil)
    }
    public init<V>(value: V, in bounds: ClosedRange<V> = 0...1, @ViewBuilder label: () -> Label,
                   @ViewBuilder currentValueLabel: () -> CurrentValueLabel)
        where BoundsLabel == EmptyView, MarkedValueLabels == EmptyView, V: BinaryFloatingPoint {
        self.init(value: value, bounds: bounds, label: label(), current: currentValueLabel(), minimum: nil, maximum: nil, marked: nil)
    }
    public init<V>(value: V, in bounds: ClosedRange<V> = 0...1, @ViewBuilder label: () -> Label,
                   @ViewBuilder currentValueLabel: () -> CurrentValueLabel, @ViewBuilder minimumValueLabel: () -> BoundsLabel,
                   @ViewBuilder maximumValueLabel: () -> BoundsLabel) where MarkedValueLabels == EmptyView, V: BinaryFloatingPoint {
        self.init(value: value, bounds: bounds, label: label(), current: currentValueLabel(), minimum: minimumValueLabel(),
                  maximum: maximumValueLabel(), marked: nil)
    }
    public init<V>(value: V, in bounds: ClosedRange<V> = 0...1, @ViewBuilder label: () -> Label,
                   @ViewBuilder currentValueLabel: () -> CurrentValueLabel, @ViewBuilder markedValueLabels: () -> MarkedValueLabels)
        where BoundsLabel == EmptyView, V: BinaryFloatingPoint {
        self.init(value: value, bounds: bounds, label: label(), current: currentValueLabel(), minimum: nil, maximum: nil,
                  marked: markedValueLabels())
    }
    public init<V>(value: V, in bounds: ClosedRange<V> = 0...1, @ViewBuilder label: () -> Label,
                   @ViewBuilder currentValueLabel: () -> CurrentValueLabel, @ViewBuilder minimumValueLabel: () -> BoundsLabel,
                   @ViewBuilder maximumValueLabel: () -> BoundsLabel, @ViewBuilder markedValueLabels: () -> MarkedValueLabels)
        where V: BinaryFloatingPoint {
        self.init(value: value, bounds: bounds, label: label(), current: currentValueLabel(), minimum: minimumValueLabel(),
                  maximum: maximumValueLabel(), marked: markedValueLabels())
    }

    var configuration: GaugeStyleConfiguration {
        GaugeStyleConfiguration(
            value: fraction,
            label: .init(base: AnyView(label)),
            currentValueLabel: currentValueLabel.map { .init(base: AnyView($0)) },
            minimumValueLabel: minimumValueLabel.map { .init(base: AnyView($0)) },
            maximumValueLabel: maximumValueLabel.map { .init(base: AnyView($0)) },
            markedValueLabels: markedValueLabels.map { AnyView($0) })
    }

    public var body: some View {
        if let style {
            style.makeBody(configuration)
        } else {
            DefaultGaugeStyle().makeBody(configuration: configuration)
        }
    }
}

// MARK: - peças de desenho (mOS)

/// Preenchimento de um Gauge: a cor de destaque, uma cor ou um degradê.
enum _MOSGaugeTint {
    case accent
    case color(Color)
    case gradient(Gradient)
}

/// Barra horizontal preenchida até a fração.
struct _MOSGaugeBar: View {
    var fraction: Double
    var thickness: CGFloat
    var tint: _MOSGaugeTint = .accent

    var body: some View {
        GeometryReader { g in
            ZStack(alignment: .leading) {
                Capsule().fill(Color.gray.opacity(0.25))
                fill.frame(width: Swift.max(thickness, g.size.width * CGFloat(fraction)))
                    .opacity(fraction > 0 ? 1 : 0)
            }
        }
        .frame(height: thickness)
    }

    @ViewBuilder
    var fill: some View {
        switch tint {
        case .accent: Capsule().fill(Color.accentColor)
        case let .color(c): Capsule().fill(c)
        case let .gradient(gr): Capsule().fill(LinearGradient(gradient: gr, startPoint: .leading, endPoint: .trailing))
        }
    }
}

/// Trilho fino com um marcador redondo na posição do valor.
struct _MOSGaugeTrack: View {
    var fraction: Double
    var tint: _MOSGaugeTint = .accent

    var body: some View {
        GeometryReader { g in
            ZStack(alignment: .leading) {
                _MOSGaugeBar(fraction: 1, thickness: 4, tint: tint).opacity(0.6)
                Circle().fill(Color.white)
                    .overlay(Circle().stroke(Color.gray.opacity(0.6), lineWidth: 1))
                    .frame(width: 9, height: 9)
                    .offset(x: Swift.max(0, (g.size.width - 9) * CGFloat(fraction)))
            }
            .frame(height: 9)
        }
        .frame(height: 9)
    }
}

/// Anel: aberto embaixo (com marcador) ou fechado e preenchido até a fração.
struct _MOSGaugeRing: View {
    var fraction: Double
    var open: Bool
    var lineWidth: CGFloat = 5
    var tint: _MOSGaugeTint = .accent

    /// fração do círculo que o anel ocupa
    var sweep: Double { open ? 0.75 : 1 }

    var body: some View {
        ZStack {
            Circle().trim(from: 0, to: CGFloat(sweep))
                .stroke(Color.gray.opacity(0.25), style: StrokeStyle(lineWidth: lineWidth, lineCap: .round))
            stroked(Circle().trim(from: 0, to: CGFloat(open ? sweep : sweep * fraction)))
                .opacity(open ? 0.7 : 1)
        }
        .rotationEffect(.degrees(open ? 135 : -90))
        .overlay(marker)
    }

    @ViewBuilder
    func stroked(_ shape: some Shape) -> some View {
        let style = StrokeStyle(lineWidth: lineWidth, lineCap: .round)
        switch tint {
        case .accent: shape.stroke(Color.accentColor, style: style)
        case let .color(c): shape.stroke(c, style: style)
        case let .gradient(gr): shape.stroke(AngularGradient(gradient: gr, center: .center), style: style)
        }
    }

    /// no anel aberto, um ponto marca o valor
    @ViewBuilder
    var marker: some View {
        if open {
            GeometryReader { g in
                let r = Swift.min(g.size.width, g.size.height) / 2
                let a = (135 + 270 * fraction) * Double.pi / 180
                Circle().fill(Color.white)
                    .overlay(Circle().stroke(Color.gray.opacity(0.7), lineWidth: 1))
                    .frame(width: lineWidth + 3, height: lineWidth + 3)
                    .position(x: g.size.width / 2 + r * CGFloat(cos(a)), y: g.size.height / 2 + r * CGFloat(sin(a)))
            }
        }
    }
}

// MARK: - estilos

/// Estilo padrão: no macOS, o de capacidade linear.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct DefaultGaugeStyle: GaugeStyle {
    @MainActor @preconcurrency public init() {}
    @MainActor @preconcurrency public func makeBody(configuration: DefaultGaugeStyle.Configuration) -> some View {
        LinearCapacityGaugeStyle().makeBody(configuration: configuration)
    }
}

@available(macOS 13.0, *)
extension GaugeStyle where Self == DefaultGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var automatic: DefaultGaugeStyle { .init() }
}

/// Rótulo em cima, barra cheia até o valor e, embaixo, os limites e o valor atual.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct LinearCapacityGaugeStyle: GaugeStyle {
    @MainActor @preconcurrency public init() {}
    @MainActor @preconcurrency public func makeBody(configuration: LinearCapacityGaugeStyle.Configuration) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            configuration.label
            _MOSGaugeBar(fraction: configuration.value, thickness: 6)
            HStack(spacing: 4) {
                configuration.minimumValueLabel
                Spacer(minLength: 0)
                configuration.currentValueLabel
                Spacer(minLength: 0)
                configuration.maximumValueLabel
            }
            .font(.caption)
            configuration.markedValueLabels.font(.caption)
        }
    }
}

@available(macOS 13.0, *)
extension GaugeStyle where Self == LinearCapacityGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var linearCapacity: LinearCapacityGaugeStyle { .init() }
}

/// Trilho fino com marcador, com os limites dos lados.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct AccessoryLinearGaugeStyle: GaugeStyle {
    @MainActor @preconcurrency public init() {}
    @MainActor @preconcurrency public func makeBody(configuration: AccessoryLinearGaugeStyle.Configuration) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            HStack(spacing: 4) {
                configuration.label
                Spacer(minLength: 0)
                configuration.currentValueLabel
            }
            .font(.caption)
            HStack(spacing: 4) {
                configuration.minimumValueLabel.font(.caption2)
                _MOSGaugeTrack(fraction: configuration.value)
                configuration.maximumValueLabel.font(.caption2)
            }
        }
    }
}

@available(macOS 13.0, *)
extension GaugeStyle where Self == AccessoryLinearGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var accessoryLinear: AccessoryLinearGaugeStyle { .init() }
}

/// Barra de capacidade compacta: rótulo em cima, valor atual embaixo.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct AccessoryLinearCapacityGaugeStyle: GaugeStyle {
    @MainActor @preconcurrency public init() {}
    @MainActor @preconcurrency public func makeBody(configuration: AccessoryLinearCapacityGaugeStyle.Configuration) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            configuration.label.font(.caption)
            _MOSGaugeBar(fraction: configuration.value, thickness: 5)
            configuration.currentValueLabel.font(.caption2)
        }
    }
}

@available(macOS 13.0, *)
extension GaugeStyle where Self == AccessoryLinearCapacityGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var accessoryLinearCapacity: AccessoryLinearCapacityGaugeStyle { .init() }
}

/// Anel aberto com marcador; o valor atual no centro e os limites nas pontas.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct AccessoryCircularGaugeStyle: GaugeStyle {
    @MainActor @preconcurrency public init() {}
    @MainActor @preconcurrency public func makeBody(configuration: AccessoryCircularGaugeStyle.Configuration) -> some View {
        ZStack {
            _MOSGaugeRing(fraction: configuration.value, open: true)
            if let current = configuration.currentValueLabel {
                current.font(.system(size: 12, weight: .semibold))
            } else {
                configuration.label.font(.caption2)
            }
            VStack {
                Spacer(minLength: 0)
                HStack {
                    configuration.minimumValueLabel
                    Spacer(minLength: 0)
                    configuration.maximumValueLabel
                }
                .font(.system(size: 8))
            }
        }
        .frame(width: 50, height: 50)
    }
}

@available(macOS 13.0, *)
extension GaugeStyle where Self == AccessoryCircularGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var accessoryCircular: AccessoryCircularGaugeStyle { .init() }
}

/// Anel fechado preenchido até o valor, com o valor atual no centro.
@available(macOS 13.0, *)
@MainActor @preconcurrency public struct AccessoryCircularCapacityGaugeStyle: GaugeStyle {
    @MainActor @preconcurrency public init() {}
    @MainActor @preconcurrency public func makeBody(configuration: AccessoryCircularCapacityGaugeStyle.Configuration) -> some View {
        ZStack {
            _MOSGaugeRing(fraction: configuration.value, open: false)
            if let current = configuration.currentValueLabel {
                current.font(.system(size: 12, weight: .semibold))
            } else {
                configuration.label.font(.caption2)
            }
        }
        .frame(width: 50, height: 50)
    }
}

@available(macOS 13.0, *)
extension GaugeStyle where Self == AccessoryCircularCapacityGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var accessoryCircularCapacity: AccessoryCircularCapacityGaugeStyle { .init() }
}

/// Anel aberto com a cor ou o degradê dado (no SwiftUI só existe no watchOS; o mOS desenha igual em qualquer lugar).
public struct CircularGaugeStyle: GaugeStyle {
    var tint: _MOSGaugeTint
    nonisolated public init() { tint = .accent }
    nonisolated public init(tint: Color) { self.tint = .color(tint) }
    nonisolated public init(tint: Gradient) { self.tint = .gradient(tint) }
    nonisolated public func makeBody(configuration: CircularGaugeStyle.Configuration) -> some View {
        ZStack {
            _MOSGaugeRing(fraction: configuration.value, open: true, lineWidth: 6, tint: tint)
            configuration.currentValueLabel.font(.system(size: 12, weight: .semibold))
        }
        .frame(width: 50, height: 50)
    }
}

extension GaugeStyle where Self == CircularGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var circular: CircularGaugeStyle { .init() }
}

/// Trilho com marcador na cor ou no degradê dado (no SwiftUI só existe no watchOS).
public struct LinearGaugeStyle: GaugeStyle {
    var tint: _MOSGaugeTint
    nonisolated public init() { tint = .accent }
    @available(*, deprecated, message: "Use ``View/tint(_)`` instead.")
    nonisolated public init(tint: Color) { self.tint = .color(tint) }
    @available(*, deprecated, message: "Use ``View/tint(_)`` instead.")
    nonisolated public init(tint: Gradient) { self.tint = .gradient(tint) }
    nonisolated public func makeBody(configuration: LinearGaugeStyle.Configuration) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            configuration.label.font(.caption)
            HStack(spacing: 4) {
                configuration.minimumValueLabel.font(.caption2)
                _MOSGaugeTrack(fraction: configuration.value, tint: tint)
                configuration.maximumValueLabel.font(.caption2)
            }
        }
    }
}

extension GaugeStyle where Self == LinearGaugeStyle {
    @_alwaysEmitIntoClient @MainActor @preconcurrency
    public static var linear: LinearGaugeStyle { .init() }
}
